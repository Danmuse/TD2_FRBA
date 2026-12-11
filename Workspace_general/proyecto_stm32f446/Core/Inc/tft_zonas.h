/*
 * tft_zonas.h
 *
 * Zonas verticales de la pantalla (portrait 240x320), iguales en todas
 * las pantallas:
 *
 *   encabezado  y =  0 ..  79   (TFT_ENC_ALTO, tft_encabezado): logo o
 *                               franja de accion, y la bateria o la
 *                               temperatura a la derecha
 *   contenido   y = 80 .. 319   (240x240: las imagenes de la W25Q128
 *                               entran enteras)
 *
 * No hay linea de ayuda: el encoder no la necesita. Las pantallas ubican
 * todo en coordenadas relativas a TFT_CONTENIDO_Y.
 */

#ifndef _TFT_ZONAS_H_
#define _TFT_ZONAS_H_

#define TFT_PANTALLA_ANCHO   240u
#define TFT_PANTALLA_ALTO    320u

#define TFT_ENC_ALTO         80u
#define TFT_CONTENIDO_Y      TFT_ENC_ALTO
#define TFT_CONTENIDO_ALTO   240u

_Static_assert(TFT_CONTENIDO_Y + TFT_CONTENIDO_ALTO == TFT_PANTALLA_ALTO,
               "el contenido tiene que llegar justo al pie");

#endif /* _TFT_ZONAS_H_ */
