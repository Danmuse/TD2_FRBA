/*
 * GenFunctions.h
 *
 *  Created on: Dec 11, 2026
 *      Author: Sebastian
 */

#ifndef __GEN_FUNCIONES_H
#define __GEN_FUNCIONES_H

#include "AD983x.h"
#include "MCP4725Ax.h"

#define DEFAULTAMPSINE	300 	//mV de offset positivo por default para senoidal
#define DEFAULTAMPTRI 	300 	//mV de offset positivo por default para triangular
#define DEFAULTAMPSQR 	1653	//mV de offset positivo por default para cuadrada

#define DEFAULTOFFSETSINE	374 	//mV de offset positivo por default para senoidal
#define DEFAULTOFFSETTRI 	374 	//mV de offset positivo por default para triangular
#define DEFAULTOFFSETSQR 	2252	//mV de offset positivo por default para cuadrada (*** FIX ***)

/* Offset fijo residual (en mV) de las etapas de salida (LM6172 o LM6171) */
#define OFFSET_SALIDA_FIJO_MV   (-38)   /* -37.5 mV */

#define VREFDAC			5000

typedef struct {
	GPIO_TypeDef* GPIOx;
	uint16_t GPIO_Pin;
} GPIO_Output_t;

bool amplitude_offset_counts(int32_t* amplitude_counts, int32_t* offset_counts, uint32_t amplitude, int32_t offset, AD983x_Waveform_t signal_type);

bool generarFuncion(AD983x_Handle_t* genHandle, uint32_t amplitude, int32_t offset, AD983x_Waveform_t signal_type, uint32_t frequency, GPIO_Output_t pin_enable);
void apagarFuncion(AD983x_Handle_t* genHandle, GPIO_Output_t pin_enable);

#endif /* __GEN_FUNCIONES_H */
