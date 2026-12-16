#include "lc_sweep.h"
#include "adc_dual.h"
#include "MCP4725Ax.h"
#include <math.h>
#include <string.h>

#define PI_D  3.14159265358979323846

typedef enum
{
    PH_IDLE = 0,
    PH_WAKE_WAIT,   /* esperando que MCLK del AD9833 se estabilice */
    PH_PROGRAM,     /* programar frecuencia del punto actual */
    PH_SETTLE,      /* esperar asentamiento (descartando mitades) */
    PH_FLUSH,       /* descartar 2 mitades mas */
    PH_ACQ          /* acumular Goertzel */
} Phase_t;

typedef struct
{
    uint32_t f_hz;     /* frecuencia del generador y del analisis */
    uint32_t D;        /* decimacion por promedio (boxcar) */
    uint32_t N;        /* muestras (decimadas) por bloque de Goertzel */
    uint32_t K;        /* bloques a promediar */
    float    coeff;    /* 2*cos(w) */
    float    inv_D;
    float    gain;     /* ganancia del boxcar a f_hz (se divide al final) */
} Step_t;

/* --- Configuracion y resultados --- */
static LcSweepConfig_t cfg;
static bool            cfg_ok = false;
static LcSweepResult_t result;

static uint32_t freq_hz[LC_SWEEP_MAX_POINTS];
static float    amp[LC_SWEEP_MAX_POINTS];
static uint16_t n_points = 0u;
static uint16_t n_bad    = 0u;
static uint16_t idx      = 0u;

/* --- Estado de la maquina --- */
static Phase_t        phase      = PH_IDLE;
static LcSweepState_t last_state = LC_SWEEP_IDLE;
static uint8_t        cap_sel    = 0u;
static Step_t         step;
static uint32_t       t0, settle_ms;
static uint8_t        flush_cnt, retries;
static uint32_t       ov_base;

/* --- Acumuladores --- */
static float    g_s1, g_s2, amp_sum;
static uint32_t g_n, dec_cnt, dec_sum, blocks;

/* ------------------------------------------------------------------------- */

static inline void pin_write(const LcPin_t *p, bool on)
{
    HAL_GPIO_WritePin(p->port, p->pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

static inline bool analog_ok(analogStatus_t st)
{
    return (st == ANALOG_HIGH) || (st == ANALOG_LOW);
}

static void outputs_off(void)
{
    pin_write(&cfg.en_opamp, false);
    for (uint8_t i = 0u; i < cfg.n_caps; i++) pin_write(&cfg.caps[i], false);
}

static void de_excite(void)
{
    outputs_off();
    adc_dual_exit();
    if (cfg.gen_shutdown != NULL)  cfg.gen_shutdown();
    else if (cfg.gen != NULL)      (void)AD983x_DeepSleep(cfg.gen);
}

static LcSweepState_t fail(LcSweepState_t err)
{
    de_excite();
    phase      = PH_IDLE;
    last_state = err;
    return err;
}

/* ------------------------------------------------------------------------- */
/* Grilla de frecuencias                                                      */

static void build_grid(void)
{
    uint32_t f  = LC_SWEEP_F_START_HZ;
    double   st = LC_SWEEP_STEP0_HZ;

    n_points = 0u;
    freq_hz[n_points++] = f;

    while ((f < LC_SWEEP_F_STOP_HZ) && (n_points < LC_SWEEP_MAX_POINTS))
    {
        f  += (uint32_t)st;
        st *= LC_SWEEP_STEP_GROWTH;
        if (f > LC_SWEEP_F_STOP_HZ) f = LC_SWEEP_F_STOP_HZ;
        freq_hz[n_points++] = f;
    }

    for (uint16_t i = 0u; i < LC_SWEEP_MAX_POINTS; i++) amp[i] = -1.0f;
}

/* ------------------------------------------------------------------------- */
/* Parametros de medicion para una frecuencia                                 */

static void compute_step(uint32_t f, Step_t *s)
{
    const double fs = ADC_DUAL_FS_HZ;
    double fd = (double)f;

    /* Decimacion: al menos MIN_SPP muestras por periodo despues de promediar */
    uint32_t D = (uint32_t)(fs / (LC_SWEEP_MIN_SPP * fd));
    if (D < 1u) D = 1u;

    double fs_eff = fs / (double)D;
    double r      = fs_eff / fd;              /* muestras por periodo */

    /* Elegir M (periodos por bloque) que deje N*f/fs_eff lo mas entero posible */
    uint32_t bestM   = LC_SWEEP_M_MIN;
    double   bestErr = 1e9;
    for (uint32_t M = LC_SWEEP_M_MIN; M <= LC_SWEEP_M_MAX; M++)
    {
        double n   = (double)M * r;
        double err = fabs(n - floor(n + 0.5));
        if (err < bestErr)
        {
            bestErr = err;
            bestM   = M;
        }
    }

    uint32_t N = (uint32_t)floor((double)bestM * r + 0.5);
    if (N < 8u) N = 8u;

    double w = 2.0 * PI_D * fd / fs_eff;

    /* Ganancia del boxcar de D muestras a la frecuencia f */
    double gain = 1.0;
    if (D > 1u)
    {
        double num = sin(PI_D * fd * (double)D / fs);
        double den = (double)D * sin(PI_D * fd / fs);
        gain = fabs(num / den);
    }

    uint32_t raw_per_block = N * D;
    uint32_t K = (LC_SWEEP_MIN_RAW_SAMPLES + raw_per_block - 1u) / raw_per_block;
    if (K < 1u) K = 1u;

    s->f_hz  = f;
    s->D     = D;
    s->N     = N;
    s->K     = K;
    s->coeff = (float)(2.0 * cos(w));
    s->inv_D = (float)(1.0 / (double)D);
    s->gain  = (float)gain;
}

/* ------------------------------------------------------------------------- */
/* Acumulacion                                                                */

static void acc_reset(void)
{
    g_s1 = 0.0f;
    g_s2 = 0.0f;
    g_n  = 0u;
    dec_cnt = 0u;
    dec_sum = 0u;
    blocks  = 0u;
    amp_sum = 0.0f;
}

/* Procesa una mitad del buffer. Retorna true si ya se juntaron K bloques. */
static bool feed_half(const uint32_t *w)
{
    float    s1 = g_s1, s2 = g_s2, asum = amp_sum;
    uint32_t n = g_n, dc = dec_cnt, ds = dec_sum, bl = blocks;

    const uint32_t D = step.D, N = step.N, K = step.K;
    const float coeff = step.coeff, invD = step.inv_D;
    const float invN2 = 2.0f / (float)N;

    for (uint32_t i = 0u; (i < ADC_DUAL_HALF_WORDS) && (bl < K); i++)
    {
        uint32_t word = w[i];

        for (uint32_t k = 0u; (k < 2u) && (bl < K); k++)
        {
            /* ADC1 (bits bajos) muestrea antes que ADC2 (bits altos) */
            ds += (k == 0u) ? (word & 0xFFFFu) : (word >> 16);

            if (++dc >= D)
            {
                float x = ((float)ds * invD) - 2048.0f;
                float s0;

                ds = 0u;
                dc = 0u;

                s0 = x + (coeff * s1) - s2;
                s2 = s1;
                s1 = s0;

                if (++n >= N)
                {
                    float p = (s1 * s1) + (s2 * s2) - (coeff * s1 * s2);
                    if (p < 0.0f) p = 0.0f;
                    asum += invN2 * sqrtf(p);
                    bl++;
                    s1 = 0.0f;
                    s2 = 0.0f;
                    n  = 0u;
                }
            }
        }
    }

    g_s1 = s1; g_s2 = s2; amp_sum = asum;
    g_n  = n;  dec_cnt = dc; dec_sum = ds; blocks = bl;

    return (bl >= K);
}

/* ------------------------------------------------------------------------- */
/* Resultado final                                                            */

static void compute_result(void)
{
    const bool want_min = cfg.find_minimum;
    int32_t  best = -1;
    double   sum  = 0.0;
    uint32_t cnt  = 0u;

    memset(&result, 0, sizeof(result));
    result.n_points = n_points;
    result.n_bad    = n_bad;

    for (uint16_t i = 0u; i < n_points; i++)
    {
        if (amp[i] < 0.0f) continue;
        sum += (double)amp[i];
        cnt++;
        if ((best < 0) ||
            (want_min  && (amp[i] < amp[best])) ||
            (!want_min && (amp[i] > amp[best])))
        {
            best = (int32_t)i;
        }
    }

    if ((cnt == 0u) || (best < 0)) return;

    double mean = sum / (double)cnt;
    result.index      = (uint16_t)best;
    result.amp_counts = amp[best];
    result.f0_hz      = (float)freq_hz[best];
    result.contrast   = (mean > 0.0)
                      ? (float)(fabs(mean - (double)amp[best]) / mean)
                      : 0.0f;

    bool interior = (best > 0) && (best < ((int32_t)n_points - 1)) &&
                    (amp[best - 1] >= 0.0f) && (amp[best + 1] >= 0.0f);

    if (interior)
    {
        double y0 = amp[best - 1], y1 = amp[best], y2 = amp[best + 1];
        double den = y0 - (2.0 * y1) + y2;

        if (fabs(den) > 1e-9)
        {
            double d = 0.5 * (y0 - y2) / den;
            if (d >  1.0) d =  1.0;
            if (d < -1.0) d = -1.0;

            double l0 = log((double)freq_hz[best - 1]);
            double l1 = log((double)freq_hz[best]);
            double l2 = log((double)freq_hz[best + 1]);
            double lf = (d >= 0.0) ? (l1 + (d * (l2 - l1))) : (l1 + (d * (l1 - l0)));

            result.f0_hz      = (float)exp(lf);
            result.amp_counts = (float)(y1 - (0.25 * (y0 - y2) * d));
        }
    }

    result.amp_volts = result.amp_counts * LC_SWEEP_VREF_VOLTS / LC_SWEEP_ADC_COUNTS;
    result.valid     = interior && (result.contrast >= LC_SWEEP_MIN_CONTRAST);
}

static LcSweepState_t finish(void)
{
    de_excite();
    compute_result();
    phase      = PH_IDLE;
    last_state = LC_SWEEP_DONE;
    return LC_SWEEP_DONE;
}

static void advance(void)
{
    idx++;
    phase = (idx >= n_points) ? PH_IDLE : PH_PROGRAM;
}

/* ------------------------------------------------------------------------- */
/* API                                                                        */

bool lc_sweep_init(const LcSweepConfig_t *config)
{
    if ((config == NULL) || (config->gen == NULL) ||
        (config->en_opamp.port == NULL) ||
        (config->n_caps > LC_SWEEP_MAX_CAPS))
    {
        cfg_ok = false;
        return false;
    }

    cfg    = *config;
    cfg_ok = true;
    phase  = PH_IDLE;
    last_state = LC_SWEEP_IDLE;
    return true;
}

LcSweepState_t lc_sweep_start(uint8_t cap_index)
{
    if (!cfg_ok)                  return LC_SWEEP_ERR_NULL;
    if (cap_index >= cfg.n_caps)  return LC_SWEEP_ERR_BAD_ARG;
    if (phase != PH_IDLE)         return LC_SWEEP_RUNNING;

    cap_sel = cap_index;
    build_grid();
    idx    = 0u;
    n_bad  = 0u;
    memset(&result, 0, sizeof(result));

    outputs_off();

    if (cfg.gen_prepare != NULL)
    {
        if (!cfg.gen_prepare()) return fail(LC_SWEEP_ERR_GEN);
    }
    else
    {
        if (!analog_ok(setVoltage(analogMCPA0_agnd, cfg.dac_amp_counts, false)))
            return fail(LC_SWEEP_ERR_DAC);
        if (!analog_ok(setVoltage(analogMCPA0_avdd, cfg.dac_off_counts, false)))
            return fail(LC_SWEEP_ERR_DAC);

        if (AD983x_Wake(cfg.gen) != AD983X_STATUS_OK)
            return fail(LC_SWEEP_ERR_GEN);
    }

    t0         = HAL_GetTick();
    phase      = PH_WAKE_WAIT;
    last_state = LC_SWEEP_RUNNING;
    return LC_SWEEP_RUNNING;
}

LcSweepState_t lc_sweep_process(void)
{
    const uint32_t *w;
    uint32_t now = HAL_GetTick();

    switch (phase)
    {
    case PH_IDLE:
        return last_state;

    case PH_WAKE_WAIT:
        if ((now - t0) < 2u) return LC_SWEEP_RUNNING;

        if (AD983x_SetWaveform(cfg.gen, AD983X_WAVE_SINE) != AD983X_STATUS_OK)
            return fail(LC_SWEEP_ERR_GEN);
        if (!adc_dual_enter())
            return fail(LC_SWEEP_ERR_ADC);

        idx   = 0u;
        phase = PH_PROGRAM;
        return LC_SWEEP_RUNNING;

    case PH_PROGRAM:
        compute_step(freq_hz[idx], &step);

        if (AD983x_SetFrequencyHz(cfg.gen, AD983X_REG_0, step.f_hz) != AD983X_STATUS_OK)
            return fail(LC_SWEEP_ERR_GEN);

        if (idx == 0u)
        {
            pin_write(&cfg.caps[cap_sel], true);
            pin_write(&cfg.en_opamp, true);
        }

        settle_ms = (LC_SWEEP_SETTLE_PERIODS * 1000u + step.f_hz - 1u) / step.f_hz;
        if (settle_ms < LC_SWEEP_SETTLE_MIN_MS) settle_ms = LC_SWEEP_SETTLE_MIN_MS;

        t0      = now;
        retries = 0u;
        phase   = PH_SETTLE;
        return LC_SWEEP_RUNNING;

    case PH_SETTLE:
        while (adc_dual_acquire(&w)) adc_dual_release();   /* descartar */
        if ((now - t0) >= settle_ms)
        {
            flush_cnt = 0u;
            phase     = PH_FLUSH;
        }
        return LC_SWEEP_RUNNING;

    case PH_FLUSH:
        if (adc_dual_acquire(&w))
        {
            adc_dual_release();
            if (++flush_cnt >= 2u)
            {
                acc_reset();
                ov_base = adc_dual_overruns();
                phase   = PH_ACQ;
            }
        }
        return LC_SWEEP_RUNNING;

    case PH_ACQ:
    {
        bool done;

        if (!adc_dual_acquire(&w)) return LC_SWEEP_RUNNING;
        done = feed_half(w);
        adc_dual_release();

        if (adc_dual_overruns() != ov_base)
        {
            /* El DMA piso datos mientras procesabamos: repetir el punto */
            if (++retries > LC_SWEEP_MAX_RETRIES)
            {
                amp[idx] = -1.0f;
                n_bad++;
                advance();
            }
            else
            {
                flush_cnt = 0u;
                phase     = PH_FLUSH;
            }
        }
        else if (done)
        {
            amp[idx] = (amp_sum / (float)blocks) / step.gain;
            advance();
        }

        if ((phase == PH_IDLE) && (idx >= n_points)) return finish();
        return LC_SWEEP_RUNNING;
    }

    default:
        return fail(LC_SWEEP_ERR_BAD_ARG);
    }
}

void lc_sweep_abort(void)
{
    if (phase == PH_IDLE) return;
    de_excite();
    phase      = PH_IDLE;
    last_state = LC_SWEEP_ABORTED;
}

bool lc_sweep_is_running(void)
{
    return (phase != PH_IDLE);
}

uint8_t lc_sweep_progress_percent(void)
{
    if (n_points == 0u) return 0u;
    if (phase == PH_IDLE) return (last_state == LC_SWEEP_DONE) ? 100u : 0u;
    return (uint8_t)(((uint32_t)idx * 100u) / n_points);
}

bool lc_sweep_get_result(LcSweepResult_t *out)
{
    if ((out == NULL) || (last_state != LC_SWEEP_DONE)) return false;
    *out = result;
    return true;
}

uint16_t lc_sweep_get_curve(const uint32_t **f, const float **a)
{
    if (f != NULL) *f = freq_hz;
    if (a != NULL) *a = amp;
    return n_points;
}
