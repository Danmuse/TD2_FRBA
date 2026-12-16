/*
 * lc_sweep.h
 *
 * Barrido de frecuencia no bloqueante para buscar la resonancia (minimo o
 * maximo de amplitud) del circuito LC.
 *
 * Por cada frecuencia: programa el AD9833, espera el asentamiento, mide la
 * amplitud en PA5 con Goertzel (ADC dual a 1.5 MSPS) y guarda A(f).
 * Al final calcula f0 con interpolacion parabolica.
 *
 * Uso: lc_sweep_init() una vez, lc_sweep_start() para arrancar, y
 * lc_sweep_process() en cada vuelta del while(1).
 */

#ifndef __LC_SWEEP_H
#define __LC_SWEEP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"
#include "AD983x.h"
#include <stdbool.h>
#include <stdint.h>

/* ------------------------------ CTES ---------------------------------- */

/* Grilla de frecuencias: f += (uint32_t)step; step *= GROWTH */
#ifndef LC_SWEEP_F_START_HZ
#define LC_SWEEP_F_START_HZ        100u
#endif
#ifndef LC_SWEEP_F_STOP_HZ
#define LC_SWEEP_F_STOP_HZ         500000u
#endif
#ifndef LC_SWEEP_STEP0_HZ
#define LC_SWEEP_STEP0_HZ          5.0
#endif
#ifndef LC_SWEEP_STEP_GROWTH
#define LC_SWEEP_STEP_GROWTH       1.02
#endif
#define LC_SWEEP_MAX_POINTS        400u

/* Asentamiento tras cambiar frecuencia: max(MIN_MS, SETTLE_PERIODS periodos) */
#ifndef LC_SWEEP_SETTLE_MIN_MS
#define LC_SWEEP_SETTLE_MIN_MS     30u
#endif
#ifndef LC_SWEEP_SETTLE_PERIODS
#define LC_SWEEP_SETTLE_PERIODS    8u
#endif

/* Muestras por periodo minimas tras decimar (D se elige para cumplirlo) */
#ifndef LC_SWEEP_MIN_SPP
#define LC_SWEEP_MIN_SPP           16.0
#endif
/* Rango de periodos por bloque de Goertzel (se elige el que deje N mas entero) */
#ifndef LC_SWEEP_M_MIN
#define LC_SWEEP_M_MIN             20u
#endif
#ifndef LC_SWEEP_M_MAX
#define LC_SWEEP_M_MAX             40u
#endif
/* Muestras crudas minimas por punto (se promedian bloques hasta llegar) */
#ifndef LC_SWEEP_MIN_RAW_SAMPLES
#define LC_SWEEP_MIN_RAW_SAMPLES   49152u
#endif
/* Reintentos de un punto si hubo overrun del DMA */
#ifndef LC_SWEEP_MAX_RETRIES
#define LC_SWEEP_MAX_RETRIES       3u
#endif
/* Contraste minimo (relativo a la media) para considerar valido el valle */
#ifndef LC_SWEEP_MIN_CONTRAST
#define LC_SWEEP_MIN_CONTRAST      0.05f
#endif

#define LC_SWEEP_VREF_VOLTS        3.3f
#define LC_SWEEP_ADC_COUNTS        4095.0f

#define LC_SWEEP_MAX_CAPS          4u

/* ------------------------------ TYPES ------------------------------------ */

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
} LcPin_t;

typedef struct
{
    AD983x_Handle_t *gen;                       /* handle ya inicializado (AD983x_Init) */
    LcPin_t          en_opamp;                  /* EN_OPAMP */
    LcPin_t          caps[LC_SWEEP_MAX_CAPS];   /* EN_FSTCAP, EN_SNDCAP, ... */
    uint8_t          n_caps;
    uint16_t         dac_amp_counts;            /* MCP4725 "agnd" (amplitud), ej. 3767 */
    uint16_t         dac_off_counts;            /* MCP4725 "avdd" (offset),   ej. 279  */
    bool             find_minimum;              /* true: busca minimo, false: maximo */

    /* Si gen_prepare != NULL, lc_sweep NO escribe los DAC ni
     * hace Wake por su cuenta: delega todo en el hook (debe dejar el generador
     * despierto, con amplitud/offset aplicados). Retorna true si salio bien.
     * Si gen_shutdown != NULL se usa en lugar de AD983x_DeepSleep. */

    bool           (*gen_prepare)(void);
    void           (*gen_shutdown)(void);
} LcSweepConfig_t;

typedef enum
{
    LC_SWEEP_IDLE = 0,
    LC_SWEEP_RUNNING,
    LC_SWEEP_DONE,
    LC_SWEEP_ABORTED,
    LC_SWEEP_ERR_NULL,
    LC_SWEEP_ERR_BAD_ARG,
    LC_SWEEP_ERR_DAC,
    LC_SWEEP_ERR_GEN,
    LC_SWEEP_ERR_ADC
} LcSweepState_t;

typedef struct
{
    bool     valid;        /* valle interior con contraste suficiente */
    uint16_t index;        /* indice del punto extremo en la grilla */
    float    f0_hz;        /* frecuencia refinada por interpolacion */
    float    amp_counts;   /* amplitud (cuentas ADC, pico) en f0 */
    float    amp_volts;    /* idem en volts en el pin (sin calibrar front-end) */
    float    contrast;     /* |media - extremo| / media */
    uint16_t n_points;
    uint16_t n_bad;        /* puntos descartados por overrun */
} LcSweepResult_t;

/* ------------------------------ PROTOCOLOS  -------------------------------------- */

bool            lc_sweep_init(const LcSweepConfig_t *config);

/* Arranca el barrido usando el capacitor caps[cap_index]. No bloquea. */
LcSweepState_t  lc_sweep_start(uint8_t cap_index);

/* Llamar en cada vuelta del loop. Retorna enseguida. */
LcSweepState_t  lc_sweep_process(void);

/* Aborta y deja todo apagado (opamp, caps, ADC dual, generador en DeepSleep). */
void            lc_sweep_abort(void);

bool            lc_sweep_is_running(void);
uint8_t         lc_sweep_progress_percent(void);

/* Valido tras LC_SWEEP_DONE */
bool            lc_sweep_get_result(LcSweepResult_t *out);

/* Curva A(f): amp < 0 marca un punto descartado */
uint16_t        lc_sweep_get_curve(const uint32_t **freq_hz, const float **amp_counts);

#ifdef __cplusplus
}
#endif

#endif /* __LC_SWEEP_H */
