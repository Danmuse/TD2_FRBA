/*
 * tft_pant_medicion.h
 *
 * Pantallas de medicion (contenido de 240x240, tft_zonas.h):
 *  - INDUCTANCE METER: L grande (16x26 escalada x2, autorrango nH..H con
 *    4 cifras) y f0, capacitor del banco usado y Rs;
 *  - QUALITY METER: Q grande, Rs, f0, X_L (= 2 pi f0 L) y L.
 * Las dos con una linea de estado (barrido con barra de progreso, OUT OF
 * RANGE, NO INDUCTOR) y guiones mientras no hay resultado.
 *
 * Detras de todo va menuBackground (tft_pant_fondo). Las filas y el
 * estado van dentro de un recuadro de interior negro, como los del
 * generador: la caja ancha (216x44) estirada a 216x136 (tft_capa_t.alto).
 * Titulo, simbolo, valores, rotulos y estado se componen sobre las capas
 * (campos con ui_field_set_capas y ui_texto_capas), sin rectangulos de
 * color. La barra de progreso se dibuja encima, entera (la parte vacia en
 * gris).
 *
 * Geometria (C = TFT_CONTENIDO_Y):
 *   titulo 11x18 centrado en y = C+2; simbolo 16x26 en (4,C+36)
 *   valor x2: 5 caracteres 32x52 en (28,C+24); unidad 16x26 en (192,C+50)
 *   recuadro 216x136 en (12,C+80)
 *   filas 11x18: rotulo en x = 32, valor (10 caracteres, a la derecha) en
 *     x = 98; L: y = C+95, C+123, C+151; Q: y = C+93, C+115, C+137, C+159
 *   estado 11x18 (16 caracteres) en (32,C+185); barra 216x8 en (12,C+224)
 */

#ifndef _TFT_PANT_MEDICION_H_
#define _TFT_PANT_MEDICION_H_

#include <stdint.h>

#include "ili9341.h"
#include "srv_medicion.h"

typedef enum {
  TFT_MED_INDUCTANCIA = 0,
  TFT_MED_CALIDAD
} tft_med_modo_t;

/* Dibuja el contenido completo (sin franja ni ayuda), con guiones */
void tft_pant_med_dibujar(ili9341_t *lcd, tft_med_modo_t modo);

/* Actualiza estado, progreso y valores (solo lo que cambia). r = NULL si
 * no hay resultado. */
void tft_pant_med_actualizar(ili9341_t *lcd, srv_med_estado_t estado, uint8_t progreso,
                             const srv_med_resultado_t *r);

#endif /* _TFT_PANT_MEDICION_H_ */
