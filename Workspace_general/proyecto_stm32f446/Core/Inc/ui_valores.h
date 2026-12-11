/*
 * ui_valores.h
 *
 * Valores del generador y de los ajustes: configuracion inicial y un paso
 * de edicion con el encoder. dir = +1 (giro horario: sumar) o -1
 * (antihorario: restar); cualquier otro valor se toma por su signo (0: no
 * cambia).
 *  - AMPLITUDE, OFFSET, MULTIPLIER y FREQUENCY se frenan en sus limites;
 *  - SIG. TYPE es ciclico (SINE -> SQUARE -> TRIANGLE -> SINE);
 *  - los ajustes se frenan en su minimo y su maximo.
 * Un valor de entrada fuera de rango se lleva primero al limite.
 * Modulo puro, sin HAL. Rangos en interfaz.h y pasos en ui_config.h.
 */

#ifndef _UI_VALORES_H_
#define _UI_VALORES_H_

#include <stdint.h>

#include "interfaz.h"

/* SINE, 1000 Hz, 1000 mVpp, 0 mV; *exponente = 3 (x10^3). Cualquiera de
 * los dos puede ser NULL. */
void ui_val_config_inicial(interfaz_gen_config_t *cfg, uint8_t *exponente);

interfaz_gen_forma_t ui_val_forma(interfaz_gen_forma_t forma, int8_t dir);

/* MULTIPLIER: x10^0 .. x10^UI_GEN_EXPONENTE_MAX */
uint8_t ui_val_exponente(uint8_t exponente, int8_t dir);

/* 100 .. 10000 mVpp, de a UI_GEN_AMPLITUD_PASO_MVPP */
uint16_t ui_val_amplitud(uint16_t mvpp, int8_t dir);

/* -5000 .. 5000 mV, de a UI_GEN_OFFSET_PASO_MV */
int16_t ui_val_offset(int16_t mv, int8_t dir);

/* 1 Hz .. 1 MHz, de a 10^exponente Hz */
uint32_t ui_val_frecuencia(uint32_t hz, uint8_t exponente, int8_t dir);

/* Ajuste: v +- paso, de minimo a maximo (d NULL o paso <= 0: v igual) */
int32_t ui_val_ajuste(const interfaz_ajuste_def_t *d, int32_t v, int8_t dir);

#endif /* _UI_VALORES_H_ */
