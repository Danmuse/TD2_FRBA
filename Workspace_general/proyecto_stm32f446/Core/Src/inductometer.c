/*
 * inductometer.c
 *
 *  Created on: Dec 12, 2026
 *      Author: ddimodica
 */

#include "inductometer.h"

static void de_excite_safe(AD983x_Handle_t *g, GPIO_Output_t pin_enable_gen, GPIO_Output_t pin_enable_opa)
{
	HAL_GPIO_WritePin(pin_enable_opa.GPIOx, pin_enable_opa.GPIO_Pin, GPIO_PIN_RESET);
	apagarFuncion(g, pin_enable_gen);
}

Excite_Status_t exciteLC(AD983x_Handle_t *generador, GPIO_Output_t pin_enable_gen, GPIO_Output_t pin_enable_opa)
{
    static const uint32_t freqs[] = { 100, 1000, 10000, 100000, 1000000 };

	if (generador == NULL) return EXCITE_ERROR_NULL_PTR;

	de_excite_safe(generador, pin_enable_gen, pin_enable_opa);

    if (!generarFuncion(generador, 1000, 0, AD983X_WAVE_SINE, 100, pin_enable_gen)) return EXCITE_ERROR_WAVING;

    for (uint32_t i = 0; i < (sizeof(freqs) / sizeof(freqs[0])); i++)
    {
        if (AD983x_SetFrequencyHz(generador, AD983X_REG_0, freqs[i]) != AD983X_STATUS_OK)
        {
        	de_excite_safe(generador, pin_enable_gen, pin_enable_opa);
            return EXCITE_ERROR_FREC;
        }
        if (i == 0) HAL_GPIO_WritePin(pin_enable_opa.GPIOx, pin_enable_opa.GPIO_Pin, GPIO_PIN_SET);
        HAL_Delay(EXCITE_STEP_MS);
    }

    de_excite_safe(generador, pin_enable_gen, pin_enable_opa);
    return EXCITE_OK;
}
