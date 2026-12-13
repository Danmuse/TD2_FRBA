/*
 * inductometer.c
 *
 *  Created on: Dec 12, 2026
 *      Author: ddimodica
 */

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
