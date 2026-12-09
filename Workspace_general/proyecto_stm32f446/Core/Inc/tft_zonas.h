/*
 * tft_zonas.h
 *
 * Zonas verticales de la pantalla (portrait 240x320), comunes a todas las
 * pantallas salvo el splash:
 *
 *   franja superior  y =   0 ..  49   (TFT_ENC_ALTO, tft_encabezado)
 *   contenido        y =  50 .. 289   (240 px: las imagenes de 240x240
 *                                      entran enteras)
 *   linea de ayuda   y = 290 .. 319   (TFT_AYUDA_ALTO, tft_ayuda)
 *
 * La franja y el contenido son fijos. TFT_AYUDA_ALTO solo ubica la linea
 * de ayuda al pie: cuando este el encoder la ayuda se saca, y la franja y
 * el contenido no se mueven.
 *
 * Las pantallas ubican todo en coordenadas relativas a TFT_CONTENIDO_Y.
 */

#ifndef _TFT_ZONAS_H_
#define _TFT_ZONAS_H_

#define TFT_PANTALLA_ANCHO   240u
#define TFT_PANTALLA_ALTO    320u

#define TFT_ENC_ALTO         50u
#define TFT_CONTENIDO_Y      TFT_ENC_ALTO
#define TFT_CONTENIDO_ALTO   240u

/* Altura de la linea de ayuda (con el separador de arriba) */
#define TFT_AYUDA_ALTO       30u
#define TFT_AYUDA_Y          (TFT_PANTALLA_ALTO - TFT_AYUDA_ALTO)

_Static_assert(TFT_CONTENIDO_Y + TFT_CONTENIDO_ALTO <= TFT_AYUDA_Y, "la ayuda pisa el contenido");

#endif /* _TFT_ZONAS_H_ */
