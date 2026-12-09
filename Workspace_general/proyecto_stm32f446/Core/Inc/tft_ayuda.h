/*
 * tft_ayuda.h
 *
 * Linea de ayuda al pie (y = TFT_AYUDA_Y .. 319, tft_zonas.h; la altura
 * TFT_AYUDA_ALTO es la unica constante de la distribucion), en todas las
 * pantallas salvo el splash (en las ilustraciones, solo el separador):
 *   - separador de 1 px arriba;
 *   - texto (7x10, hasta 34 caracteres en x = 1): en reposo, que hace
 *     cada pulsacion; mientras el pulsador esta apretado, lo que va a
 *     pasar al soltar;
 *   - indicador del tiempo apretado: barra de 232x4 en x = 4 que
 *     representa 5 s, con una marca de 8 px en los 2 s; gris antes de los
 *     2 s, naranja de 2 a 5 s, rojo desde los 5 s.
 * El texto y el indicador (19 px) van centrados en vertical debajo del
 * separador: con 30 px, texto en y = 296 y barra en 309; con 24 px, texto
 * en 299 y barra en 312.
 */

#ifndef _TFT_AYUDA_H_
#define _TFT_AYUDA_H_

#include <stdint.h>

#include "ili9341.h"
#include "tft_zonas.h"      /* TFT_AYUDA_Y, TFT_AYUDA_ALTO */

#define TFT_AYUDA_LARGO    34u
#define TFT_AYUDA_TEXTO_X  1u
#define TFT_AYUDA_TEXTO_Y  (TFT_AYUDA_Y + 1u + (TFT_AYUDA_ALTO - 20u) / 2u)
#define TFT_AYUDA_MARCA_Y  (TFT_AYUDA_TEXTO_Y + 11u)
#define TFT_AYUDA_BARRA_X  4u
#define TFT_AYUDA_BARRA_Y  (TFT_AYUDA_MARCA_Y + 2u)
#define TFT_AYUDA_BARRA_W  232u
#define TFT_AYUDA_BARRA_H  4u

/* Dibuja la linea completa (fondo, separador, texto y barra vacia) */
void tft_ayuda_dibujar(ili9341_t *lcd, const char *texto, uint16_t color);

/* Dibuja la zona solo con el separador, sin texto ni indicador (las
 * ilustraciones: el pulsador no hace nada) */
void tft_ayuda_vacia(ili9341_t *lcd);

/* Cambia el texto (solo las celdas que cambian) */
void tft_ayuda_texto(ili9341_t *lcd, const char *texto, uint16_t color);

/* Indicador: ms que lleva apretado el pulsador (0 = barra vacia). Solo
 * redibuja si cambia lo que se ve. */
void tft_ayuda_tiempo(ili9341_t *lcd, uint32_t ms);

/* Ancho lleno de la barra para ms (pura, para tests) */
uint16_t tft_ayuda_ancho_barra(uint32_t ms);

#endif /* _TFT_AYUDA_H_ */
