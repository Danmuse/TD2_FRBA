/*
 * inductometer.c
 *
 *  Created on: Dec 12, 2026
 *      Author: ddimodica
 */

#include "inductometer.h"

#define EXCITE_CAP_INDEX        1u
#define EXCITE_START_FREQ_HZ    100u
#define EXCITE_START_AMP_MVPP   600u

static AD983x_Handle_t *s_gen;
static GPIO_Output_t    s_pin_gen;
static bool             s_running = false;

static bool hook_prepare(void)
{
    return generarFuncion(s_gen, EXCITE_START_AMP_MVPP, 0, AD983X_WAVE_SINE,
                          EXCITE_START_FREQ_HZ, s_pin_gen);
}

static void hook_shutdown(void)
{
    apagarFuncion(s_gen, s_pin_gen);
}

/*
static void de_excite_safe(AD983x_Handle_t *g, GPIO_Output_t pin_enable_gen, GPIO_Output_t pin_enable_opa, GPIO_Output_t* pins_enable_caps, uint16_t total_pins_caps)
{
	for (uint16_t i = 0; i < total_pins_caps; i++) {
		HAL_GPIO_WritePin(pins_enable_caps[i].GPIOx, pins_enable_caps[i].GPIO_Pin, GPIO_PIN_RESET);
	}
	HAL_GPIO_WritePin(pin_enable_opa.GPIOx, pin_enable_opa.GPIO_Pin, GPIO_PIN_RESET);
	apagarFuncion(g, pin_enable_gen);
}
*/

static Excite_Status_t map_state(LcSweepState_t s)
{
    switch (s) {
    case LC_SWEEP_RUNNING:      return EXCITE_RUNNING;
    case LC_SWEEP_DONE:         return EXCITE_OK;
    case LC_SWEEP_ERR_NULL:
    case LC_SWEEP_ERR_BAD_ARG:  return EXCITE_ERROR_NULL_PTR;
    case LC_SWEEP_ERR_DAC:      return EXCITE_ERROR_DAC;
    case LC_SWEEP_ERR_GEN:      return EXCITE_ERROR_WAVING;
    case LC_SWEEP_ERR_ADC:      return EXCITE_ERROR_ADC;
    case LC_SWEEP_ABORTED:      /* abortado por el usuario: lo tratamos como fin */
    default:                    return EXCITE_OK;
    }
}		// El mapeo convierte el error de lc_sweep a un error de exciteLC

Excite_Status_t exciteLC(AD983x_Handle_t *generador, GPIO_Output_t pin_enable_gen, GPIO_Output_t pin_enable_opa, GPIO_Output_t* pins_enable_caps, uint16_t total_pins_caps)
{
	 LcSweepState_t st;

	    if (!s_running)		// Flag para no solapar llamados
	    {
	        LcSweepConfig_t cfg = {0};

	        if ((generador == NULL) || (pins_enable_caps == NULL)) return EXCITE_ERROR_NULL_PTR;

	        if ((total_pins_caps <= EXCITE_CAP_INDEX) || (total_pins_caps > LC_SWEEP_MAX_CAPS))
	            return EXCITE_ERROR_NULL_PTR;	// Capacitor indicado no existe

	        s_gen     = generador;
	        s_pin_gen = pin_enable_gen;

	        cfg.gen          = generador;
	        cfg.en_opamp.port = pin_enable_opa.GPIOx;
	        cfg.en_opamp.pin  = pin_enable_opa.GPIO_Pin;
	        cfg.n_caps       = (uint8_t)total_pins_caps;

	        for (uint16_t i = 0; i < total_pins_caps; i++) {
	            cfg.caps[i].port = pins_enable_caps[i].GPIOx;
	            cfg.caps[i].pin  = pins_enable_caps[i].GPIO_Pin;
	        }

	        cfg.find_minimum = true;
	        cfg.gen_prepare  = hook_prepare;
	        cfg.gen_shutdown = hook_shutdown;

	        if (!lc_sweep_init(&cfg)) return EXCITE_ERROR_NULL_PTR;

	        st = lc_sweep_start(EXCITE_CAP_INDEX);	// Comienza a sweepear

	        if (st != LC_SWEEP_RUNNING) return map_state(st);

	        s_running = true;
	        return EXCITE_RUNNING;
	    }

	    st = lc_sweep_process();

	    if (st != LC_SWEEP_RUNNING) s_running = false;   /* terminó: la próxima llamada reinicia */
	    return map_state(st);
}

void exciteLC_Abort(void)
{
    if (s_running) { lc_sweep_abort(); s_running = false; }
}

bool exciteLC_GetResult(LcSweepResult_t *out)
{
    return lc_sweep_get_result(out);
}

/*
#include "inductometer.h"

static void de_excite_safe(AD983x_Handle_t *g, GPIO_Output_t pin_enable_gen, GPIO_Output_t pin_enable_opa, GPIO_Output_t* pins_enable_caps, uint16_t total_pins_caps)
{
	for (uint16_t i = 0; i < total_pins_caps; i++) {
		HAL_GPIO_WritePin(pins_enable_caps[i].GPIOx, pins_enable_caps[i].GPIO_Pin, GPIO_PIN_RESET);
	}
	HAL_GPIO_WritePin(pin_enable_opa.GPIOx, pin_enable_opa.GPIO_Pin, GPIO_PIN_RESET);
	apagarFuncion(g, pin_enable_gen);
}

Excite_Status_t exciteLC(AD983x_Handle_t *generador, GPIO_Output_t pin_enable_gen, GPIO_Output_t pin_enable_opa, GPIO_Output_t* pins_enable_caps, uint16_t total_pins_caps)
{
    static uint32_t current_freq = 100;

    double freq_step = 5.0;
    const double FREQ_EXP_FACTOR = 1.02;
    // f(384) = 100 + 5.0 * (\frac{r^{i_max} - 1}{r - 1}) < 500000, siendo i_max = 384 y r /aprox 1.02

	if (generador == NULL) return EXCITE_ERROR_NULL_PTR;

	de_excite_safe(generador, pin_enable_gen, pin_enable_opa, pins_enable_caps, total_pins_caps);

    for (uint32_t i = 0; i < 384; i++) {
        if (i == 0) {
        	int32_t amplitude_counts, offset_counts;
        	// 600mVpp de amplitud para una senoidal es lo minimo que se puede ingresar dado que el multiplicador no atenua la amplitud original
        	if (!generarFuncion(generador, 600, 0, AD983X_WAVE_SINE, current_freq, pin_enable_gen)) return EXCITE_ERROR_WAVING;
        	HAL_GPIO_WritePin(pin_enable_opa.GPIOx, pin_enable_opa.GPIO_Pin, GPIO_PIN_SET);
        	HAL_GPIO_WritePin(pins_enable_caps[1].GPIOx, pins_enable_caps[1].GPIO_Pin, GPIO_PIN_SET);

        	for (uint32_t j = 0; j < 400; j++) {
            	amplitude_offset_counts(&amplitude_counts, &offset_counts, 600 + j, 0, AD983X_WAVE_SINE);
            	HAL_Delay(2);
        	}
        } else {
        	if (AD983x_SetFrequencyHz(generador, AD983X_REG_0, current_freq) != AD983X_STATUS_OK) {
				de_excite_safe(generador, pin_enable_gen, pin_enable_opa, pins_enable_caps, total_pins_caps);
				return EXCITE_ERROR_FREC;
			}
        }

        current_freq += (uint32_t)freq_step;
		freq_step *= FREQ_EXP_FACTOR;
		if (current_freq > 500000u) current_freq = 500000u;
        HAL_Delay(EXCITE_STEP_MS);
    }

    de_excite_safe(generador, pin_enable_gen, pin_enable_opa, pins_enable_caps, total_pins_caps);
    return EXCITE_OK;
}
*/
