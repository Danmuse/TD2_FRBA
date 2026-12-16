/*
 * adc_dual.c
 *
 * Requiere (generado por CubeMX):
 *   - hadc1 (PA4 base, DMA2_Stream0 vinculado), hadc2 (canal 5)
 *   - htim2: PSC=0, ARR=119, TRGO = Update Event
 *   - DMA2_Stream0_IRQHandler llamando a HAL_DMA_IRQHandler(&hdma_adc1)
 */

#include "adc_dual.h"
#include "main.h"

extern ADC_HandleTypeDef hadc1;
extern ADC_HandleTypeDef hadc2;
extern TIM_HandleTypeDef htim2;

_Static_assert((ADC_DUAL_BUF_WORDS % 2u) == 0u, "ADC_DUAL_BUF_WORDS debe ser par");

static uint32_t adc_buf[ADC_DUAL_BUF_WORDS] __attribute__((aligned(4)));

static volatile int8_t   pending  = -1;     /* mitad lista (0/1) o -1 */
static volatile bool     busy     = false;  /* main esta procesando una mitad */
static volatile uint32_t overruns = 0u;
static volatile bool     active   = false;

volatile uint32_t dbg_dt, dbg_last;				// DEBUG


bool     adc_dual_is_active(void) { return active; }
uint32_t adc_dual_overruns(void)  { return overruns; }

/* ------------------------------------------------------------------------- */

bool adc_dual_enter(void)
{
    ADC_ChannelConfTypeDef ch = {0};
    ADC_MultiModeTypeDef   mm = {0};

    if (active) return true;

    HAL_ADC_Stop(&hadc1);
    HAL_ADC_Stop(&hadc2);

    /* ADC1 (master): trigger por TIM2 TRGO y DMA continuo */
    hadc1.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_RISING;
    hadc1.Init.ExternalTrigConv      = ADC_EXTERNALTRIGCONV_T2_TRGO;
    hadc1.Init.DMAContinuousRequests = ENABLE;
    hadc1.Init.EOCSelection          = ADC_EOC_SEQ_CONV;
    if (HAL_ADC_Init(&hadc1) != HAL_OK) return false;

    /* ADC2 (slave): sin trigger propio */
    hadc2.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc2.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    hadc2.Init.DMAContinuousRequests = ENABLE;
    hadc2.Init.EOCSelection          = ADC_EOC_SEQ_CONV;
    if (HAL_ADC_Init(&hadc2) != HAL_OK) return false;

    /* Ambos miden PA5 con 15 ciclos de muestreo */
    ch.Channel      = ADC_CHANNEL_5;
    ch.Rank         = 1;
    ch.SamplingTime = ADC_SAMPLETIME_15CYCLES;
    if (HAL_ADC_ConfigChannel(&hadc1, &ch) != HAL_OK) return false;
    if (HAL_ADC_ConfigChannel(&hadc2, &ch) != HAL_OK) return false;

    mm.Mode             = ADC_DUALMODE_INTERL;
    mm.DMAAccessMode    = ADC_DMAACCESSMODE_2;
    mm.TwoSamplingDelay = ADC_TWOSAMPLINGDELAY_20CYCLES;
    if (HAL_ADCEx_MultiModeConfigChannel(&hadc1, &mm) != HAL_OK) return false;

    pending  = -1;
    busy     = false;
    overruns = 0u;
    active   = true;

    /* Orden: slave, master + DMA, y por ultimo el timer */
    if (HAL_ADC_Start(&hadc2) != HAL_OK)
    {
        active = false;
        return false;
    }
    if (HAL_ADCEx_MultiModeStart_DMA(&hadc1, adc_buf, ADC_DUAL_BUF_WORDS) != HAL_OK)
    {
        HAL_ADC_Stop(&hadc2);
        active = false;
        return false;
    }

    __HAL_TIM_SET_COUNTER(&htim2, 0u);
    if (HAL_TIM_Base_Start(&htim2) != HAL_OK)
    {
        HAL_ADCEx_MultiModeStop_DMA(&hadc1);
        HAL_ADC_Stop(&hadc2);
        active = false;
        return false;
    }
    return true;
}

void adc_dual_exit(void)
{
    ADC_ChannelConfTypeDef ch = {0};
    ADC_MultiModeTypeDef   mm = {0};

    if (!active) return;

    HAL_TIM_Base_Stop(&htim2);               /* primero el trigger */
    HAL_ADCEx_MultiModeStop_DMA(&hadc1);
    HAL_ADC_Stop(&hadc2);

    mm.Mode = ADC_MODE_INDEPENDENT;
    HAL_ADCEx_MultiModeConfigChannel(&hadc1, &mm);

    /* ADC2: config base */
    hadc2.Init.DMAContinuousRequests = DISABLE;
    hadc2.Init.EOCSelection          = ADC_EOC_SINGLE_CONV;
    HAL_ADC_Init(&hadc2);

    /* ADC1: vuelve a PA4 por polling */
    hadc1.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_NONE;
    hadc1.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    hadc1.Init.DMAContinuousRequests = DISABLE;
    hadc1.Init.EOCSelection          = ADC_EOC_SINGLE_CONV;
    HAL_ADC_Init(&hadc1);

    ch.Channel      = ADC_CHANNEL_4;
    ch.Rank         = 1;
    ch.SamplingTime = ADC_SAMPLETIME_84CYCLES;
    HAL_ADC_ConfigChannel(&hadc1, &ch);

    pending = -1;
    busy    = false;
    active  = false;
}

/* ------------------------------------------------------------------------- */

bool adc_dual_acquire(const uint32_t **words)
{
    int8_t   h;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    h = pending;
    if (h >= 0)
    {
        pending = -1;
        busy    = true;
    }
    __set_PRIMASK(primask);

    if (h < 0) return false;

    *words = &adc_buf[(h != 0) ? ADC_DUAL_HALF_WORDS : 0u];
    return true;
}

void adc_dual_release(void)
{
    busy = false;
}

/* ------------------------------------------------------------------------- */
/* Callbacks del DMA (ISR): solo marcan. Si llega una mitad nueva mientras la
 * anterior sigue sin consumir o en proceso, esa data ya se esta pisando. */

static inline void on_half(int8_t h)
{
	uint32_t now = DWT->CYCCNT;
	dbg_dt   = now - dbg_last;
	dbg_last = now;

	if ((pending != -1) || busy) overruns++;
	pending = h;
}

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc == &hadc1) on_half(0);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc == &hadc1) on_half(1);
}

void HAL_ADC_ErrorCallback(ADC_HandleTypeDef *hadc)
{
    if ((hadc == &hadc1) || (hadc == &hadc2)) overruns++;
}
