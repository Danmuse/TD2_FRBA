/*
 * ui_entrada.h
 *
 * Entradas fisicas de la interfaz, muestreadas cada 1 ms desde el
 * despacho de la interfaz (EV_MUESTREO): el resultado son las mismas tres
 * entradas de interfaz.h (giro horario, giro antihorario y pulsar).
 *
 *  - Encoder: el giro sale de la diferencia de g_encoder.position entre
 *    dos muestras; despues de leerla se vuelve a poner en el centro del
 *    rango (50), en una seccion critica para no perder un paso de la
 *    interrupcion de CLK. El driver no se toca ni se satura (en 1 ms no
 *    hay 50 pasos). La primera muestra se descarta (toma la referencia).
 *    Si el rango del driver no incluye el centro (antes de
 *    RotaryEncoder_Init es 0..0), no hay giros.
 *    Sentido y pasos por detente: UI_ENCODER_INVERTIR y
 *    UI_ENCODER_PASOS_POR_DETENTE (ui_config.h).
 *  - Pulsador SW_ENC (PC13), con antirrebote (UI_ANTIRREBOTE_MS). En la
 *    placa, PULSAR al apretar. En la Nucleo (B1): menos de UI_B1_LARGA_MS
 *    = giro horario (al soltar); al cumplir UI_B1_LARGA_MS apretado =
 *    PULSAR (una vez; el soltar ya no cuenta). Si arranca apretado, esa
 *    pulsacion no cuenta. No usa RotaryEncoder_ButtonPressed.
 *  - Terminal (UI_TERMINAL): 'a' antihorario, 'd' horario, Enter pulsar
 *    (CR, LF o CR+LF cuentan una vez), con HAL_UART_Receive sin espera.
 */

#ifndef _UI_ENTRADA_H_
#define _UI_ENTRADA_H_

#include <stdbool.h>
#include <stdint.h>

#include "interfaz.h"

/* Entradas que puede devolver una muestra (lo que no entra en el encoder
 * queda para la proxima) */
#define UI_ENTRADA_MAX  8u

/* Estado inicial (llamar al arrancar la interfaz) */
void ui_entrada_iniciar(uint32_t ahora_ms);

/* Una muestra: deja en ev[] las entradas detectadas y devuelve cuantas
 * (como mucho max). Orden: el pulsador (como mucho una, nunca se pierde),
 * la terminal y el encoder; lo que no entra queda para la proxima muestra
 * (la terminal, en la UART; el encoder, acumulado). */
uint8_t ui_entrada_muestrear(uint32_t ahora_ms, interfaz_entrada_t ev[], uint8_t max);

#endif /* _UI_ENTRADA_H_ */
