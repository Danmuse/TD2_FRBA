/*
 * tft_ayuda.h
 *
 * Linea de ayuda al pie (y 296..319), en todas las pantallas salvo el
 * splash y las ilustraciones:
 *   - texto (7x10, hasta 34 caracteres en (1,299)): en reposo, que hace
 *     cada pulsacion; mientras el pulsador esta apretado, lo que va a
 *     pasar al soltar;
 *   - indicador del tiempo apretado: barra de 232x4 en (4,312) que
 *     representa 5 s, con una marca en los 2 s; gris antes de los 2 s,
 *     naranja de 2 a 5 s, rojo desde los 5 s.
 */

#ifndef _TFT_AYUDA_H_
#define _TFT_AYUDA_H_

#include <stdint.h>

#include "ili9341.h"

#define TFT_AYUDA_Y        296u
#define TFT_AYUDA_LARGO    34u
#define TFT_AYUDA_BARRA_X  4u
#define TFT_AYUDA_BARRA_Y  312u
#define TFT_AYUDA_BARRA_W  232u
#define TFT_AYUDA_BARRA_H  4u

/* Dibuja la linea completa (fondo, separador, texto y barra vacia) */
void tft_ayuda_dibujar(ili9341_t *lcd, const char *texto, uint16_t color);

/* Cambia el texto (solo las celdas que cambian) */
void tft_ayuda_texto(ili9341_t *lcd, const char *texto, uint16_t color);

/* Indicador: ms que lleva apretado el pulsador (0 = barra vacia). Solo
 * redibuja si cambia lo que se ve. */
void tft_ayuda_tiempo(ili9341_t *lcd, uint32_t ms);

/* Ancho lleno de la barra para ms (pura, para tests) */
uint16_t tft_ayuda_ancho_barra(uint32_t ms);

#endif /* _TFT_AYUDA_H_ */
