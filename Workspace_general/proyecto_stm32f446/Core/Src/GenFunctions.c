/*
 * GenFunctions.c
 *
 *  Created on: Dec 11, 2026
 *      Author: Sebastian
 */

#include "GenFunctions.h"

bool amplitude_offset_counts(int32_t* amplitude_counts, int32_t* offset_counts, uint32_t amplitude, int32_t offset, AD983x_Waveform_t signal_type) {
	uint32_t DefOff, DefAmp;
	int32_t  dac0_mV, dac1_mV;

	if (amplitude == 0u) return false;

	switch (signal_type) {
		case AD983X_WAVE_SINE:
			DefAmp = DEFAULTAMPSINE;
			DefOff = DEFAULTOFFSETSINE;
			break;

		case AD983X_WAVE_SQUARE:
			DefAmp = DEFAULTAMPSQR;
			DefOff = DEFAULTOFFSETSQR;
			break;

		case AD983X_WAVE_TRIANGLE:
			DefAmp = DEFAULTAMPTRI;
			DefOff = DEFAULTOFFSETTRI;
			break;

		default:
			DefAmp = DEFAULTAMPSINE;
			DefOff = DEFAULTOFFSETSINE;
			break;
	}

	/* DAC0 (mV) = (5000 * DefAmp_pico) / (Amp_pp / 2) */
	dac0_mV = (int32_t)((10000u * DefAmp) / amplitude);

	/* Compensacion de 2 puntos: incluye el offset previo (DefOff) y el offset fijo de salida */
	int32_t offsetTotalSalida = offset - OFFSET_SALIDA_FIJO_MV; /* Offset - (-38) = Offset + 38 */
	dac1_mV = (int32_t)DefOff - ((offsetTotalSalida * dac0_mV) / 5000);

	/* Conversion a cuentas de 12 bits (0..4095) con redondeo */
	*amplitude_counts = ((dac0_mV * 4095) + (VREFDAC / 2)) / VREFDAC;
	*offset_counts = ((dac1_mV * 4095) + (VREFDAC / 2)) / VREFDAC;

	/* Validar rango fisico del DAC MCP4725 */
	return (*amplitude_counts < 0) || (*amplitude_counts > 4095) || (*offset_counts < 0) || (*offset_counts > 4095) ? false : true;
}

bool generarFuncion(AD983x_Handle_t* genHandle, uint32_t amplitude, int32_t offset, AD983x_Waveform_t signal_type, uint32_t frequency, GPIO_Output_t pin_enable) {
    int32_t cuentasDAC0, cuentasDAC1;

    if ((genHandle == NULL) || !amplitude_offset_counts(&cuentasDAC0, &cuentasDAC1, amplitude, offset, signal_type)) return false;

    AD983x_Wake(genHandle);
    AD983x_SetWaveform(genHandle, signal_type);
    AD983x_SetFrequencyHz(genHandle, AD983X_REG_0, frequency);

    setVoltage(analogMCPA0_agnd, (uint16_t)cuentasDAC0, false);
    setVoltage(analogMCPA0_avdd, (uint16_t)cuentasDAC1, false);

    HAL_GPIO_WritePin(pin_enable.GPIOx, pin_enable.GPIO_Pin, GPIO_PIN_SET);

    return true;
}

void apagarFuncion(AD983x_Handle_t* genHandle, GPIO_Output_t pin_enable) {
	HAL_GPIO_WritePin(pin_enable.GPIOx, pin_enable.GPIO_Pin, GPIO_PIN_RESET);
	setVoltage(analogMCPA0_agnd, 0, false);
	setVoltage(analogMCPA0_avdd, 0, false);
	while (AD983x_DeepSleep(genHandle) != AD983X_STATUS_OK) {
		  // Como buena practica, se prohibe continuar en caso de que
		  // la salida del generador de funciones no sea nula.
	  }
}
