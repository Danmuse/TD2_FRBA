/*
 * ui_valores.h
 *
 * Valores del generador: configuracion inicial y avance de un paso en
 * edicion (con el pulsador cada pulsacion corta avanza un paso; al pasar
 * el maximo vuelve al minimo). Modulo puro, sin HAL.
 *
 * Rangos PROVISORIOS en ui_config.h. Con el encoder (reservado) se
 * sumaria el paso para atras.
 */

#ifndef _UI_VALORES_H_
#define _UI_VALORES_H_

#include <stdint.h>

#include "srv_generador.h"

/* SINE, 1 kHz, x10^3, 1,0 Vpp, 0,0 V */
void ui_val_config_inicial(srv_gen_config_t *cfg);

/* SINE -> SQUARE -> TRIANGLE -> SINE */
srv_gen_forma_t ui_val_forma_siguiente(srv_gen_forma_t forma);

/* x10^0 .. x10^5, ciclico */
uint8_t ui_val_exponente_siguiente(uint8_t exponente);

/* 0,1 .. 10,0 Vpp de a 0,1 V; despues del maximo, el minimo */
uint16_t ui_val_amplitud_siguiente(uint16_t mvpp);

/* -5,0 .. +5,0 V de a 0,1 V; despues del maximo, el minimo */
int16_t ui_val_offset_siguiente(int16_t mv);

/* PROVISORIO (el multiplicador se va a redefinir): 1 Hz .. 1 MHz con paso
 * 10^exponente; al pasar el maximo vuelve al minimo. Toda la regla esta
 * en esta funcion. */
uint32_t ui_val_frecuencia_siguiente(uint32_t hz, uint8_t exponente);

#endif /* _UI_VALORES_H_ */
