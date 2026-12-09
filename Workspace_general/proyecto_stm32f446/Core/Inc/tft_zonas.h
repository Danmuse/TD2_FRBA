/*
 * tft_zonas.h
 *
 * Zonas verticales de la pantalla (portrait 240x320), comunes a todas las
 * pantallas salvo el splash:
 *
 *   franja superior  y = 0 .. TFT_ENC_ALTO - 1           (tft_encabezado)
 *   contenido        y = TFT_CONTENIDO_Y, 240 px de alto  (las imagenes de
 *                                                          240x240 entran
 *                                                          enteras)
 *   linea de ayuda   y = TFT_AYUDA_Y .. 319               (tft_ayuda)
 *
 * La altura de la ayuda es la UNICA constante de la distribucion: la
 * franja se queda con lo que sobra (320 - 240 - ayuda). Con 30, franja de
 * 50 y ayuda de 30; con 24, franja de 56 y ayuda de 24. Cuando este el
 * encoder y se saque la linea de ayuda, se cambia solo TFT_AYUDA_ALTO.
 *
 * Las pantallas ubican todo en coordenadas relativas a TFT_CONTENIDO_Y.
 */

#ifndef _TFT_ZONAS_H_
#define _TFT_ZONAS_H_

#define TFT_PANTALLA_ANCHO   240u
#define TFT_PANTALLA_ALTO    320u

/* Altura de la linea de ayuda (con el separador de arriba) */
#ifndef TFT_AYUDA_ALTO
#define TFT_AYUDA_ALTO       30u
#endif

#define TFT_CONTENIDO_ALTO   240u
#define TFT_AYUDA_Y          (TFT_PANTALLA_ALTO - TFT_AYUDA_ALTO)
#define TFT_CONTENIDO_Y      (TFT_AYUDA_Y - TFT_CONTENIDO_ALTO)
#define TFT_ENC_ALTO         TFT_CONTENIDO_Y

#endif /* _TFT_ZONAS_H_ */
