/*
 * GenFunctions.c
 *
 *  Created on: Dec 11, 2026
 *      Author: Sebastian
 */

#include "GenFunctions.h"

//Todos los valores estan en mV
uint32_t generarFuncion(AD983x_Handle_t* genHandle, uint32_t Amp, uint32_t Offset, AD983x_Waveform_t SigType, uint32_t Freq, GPIO_Output_t pin_enable)
{
	//El maximo de Amplitud que se puede llegar es 2457mV, cualquier valor mayor resultará en la misma amplitud resultante
	uint32_t DefAmp;
	uint32_t DefOff;
	uint16_t valorDAC0;
	uint16_t valorDAC1;

	if(Amp == 0 || Amp > 2457) //Cualquier valor de amplitud pedido menor a 0.3mV hace que el DAC0 pase los 5V
	{
		return 0;
	}

	switch(SigType)
	{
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

	valorDAC0 = (5 * DefAmp)/(Amp);
	valorDAC1 = DefOff - ((Offset * valorDAC0)/(5));

	valorDAC0 = ((valorDAC0 * 4095)/VREFDAC) + 0.5;	//paso los valores a sus equivalentes en cuentas
	valorDAC1 = ((valorDAC1 * 4095)/VREFDAC) + 0.5;	//el 0.5 es para redondearlo al entero mas cercano

	if(valorDAC0 < 0 || valorDAC0 > 4096 || valorDAC1 < 0 || valorDAC1 > 4096)
		return 0;

	AD983x_Wake(genHandle);
	AD983x_SetWaveform(genHandle, SigType);
	AD983x_SetFrequencyHz(genHandle, AD983X_REG_0, Freq);

	setVoltage(analogMCPA0_agnd, valorDAC0, false);
	setVoltage(analogMCPA0_avdd, valorDAC1, false);

	HAL_GPIO_WritePin(pin_enable.GPIOx, pin_enable.GPIO_Pin, GPIO_PIN_SET);

	return 1;
}

void apagarFuncion(AD983x_Handle_t* genHandle, GPIO_Output_t pin_enable) {
	HAL_GPIO_WritePin(pin_enable.GPIOx, pin_enable.GPIO_Pin, GPIO_PIN_RESET);
	while (AD983x_DeepSleep(genHandle) != AD983X_STATUS_OK) {
		  // Como buena practica, se prohibe continuar en caso de que
		  // la salida del generador de funciones no sea nula.
	  }
}
