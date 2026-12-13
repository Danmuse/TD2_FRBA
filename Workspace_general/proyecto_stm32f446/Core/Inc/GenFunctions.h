/*
 * GenFunctions.h
 *
 *  Created on: Dec 11, 2026
 *      Author: Sebastian
 */

#ifndef __GENFUNCIONES_H_
#define __GENFUNCIONES_H_

#include "AD983x.h"
#include "MCP4725Ax.h"

#define DEFAULTAMPSINE	300 	//mV de offset positivo por default para senoidal
#define DEFAULTAMPTRI 	298 	//mV de offset positivo por default para triangular
#define DEFAULTAMPSQR 	1660	//mV de offset positivo por default para cuadrada

#define DEFAULTOFFSETSINE	344 	//mV de offset positivo por default para senoidal
#define DEFAULTOFFSETTRI 	342 	//mV de offset positivo por default para triangular
#define DEFAULTOFFSETSQR 	1700	//mV de offset positivo por default para cuadrada

#define VREFDAC			5000

typedef struct {
	GPIO_TypeDef* GPIOx;
	uint16_t GPIO_Pin;
} GPIO_Output_t;

uint32_t generarFuncion(AD983x_Handle_t* genHandle, uint32_t Amp, uint32_t Offset, AD983x_Waveform_t SigType, uint32_t Freq, GPIO_Output_t pin_enable);
void apagarFuncion(AD983x_Handle_t* genHandle, GPIO_Output_t pin_enable);

#endif /* __GENFUNCIONES_H_ */
