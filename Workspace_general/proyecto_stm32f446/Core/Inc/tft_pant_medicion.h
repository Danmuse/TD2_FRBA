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
 * Geometria (C = TFT_CONTENIDO_Y):
 *   titulo 11x18 centrado en y = C+6; simbolo 16x26 en (4,C+44)
 *   valor x2: 5 caracteres 32x52 en (28,C+32); unidad 16x26 en (192,C+58)
 *   filas 11x18: rotulo en x = 8, valor (10 caracteres, a la derecha) en
 *     x = 122; L: y = C+96, C+120, C+144; Q: y = C+92, C+114, C+136, C+158
 *   estado 11x18 en (8, C+178 | C+182); barra 224x8 en (8, C+202 | C+206)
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
