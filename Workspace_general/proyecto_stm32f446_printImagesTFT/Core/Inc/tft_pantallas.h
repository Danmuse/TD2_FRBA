/*
 * tft_pantallas.h
 *
 * Capa de pantallas: pantalla de prueba del display en el proyecto
 * proyecto_stm32f446 (placa InducQGen v3.0 / NUCLEO-F446RE).
 *
 *   Titulo:     texto fijo, se dibuja una vez
 *   Segundos:   segundos desde el arranque (ui_field_t grande, 16x26)
 *   SW_ENC:     nivel crudo 0/1 del pin SW_ENC (PC13)
 *   Pie:        explica ambos campos
 *
 * Esta capa no lee pines ni el tick: solo muestra el modelo que recibe.
 * Uso (lo hace tft_app.c):
 *    pantallas_init(lcd);           // una vez
 *    ...
 *    datos.segundos = ...;          // a 4 Hz
 *    datos.sw_enc   = ...;
 *    pantallas_tick(&datos);
 *
 * Para agregar contenido: sumar campos a pantalla_datos_t, declarar un
 * ui_field_t en tft_pantallas.c, inicializarlo en layout() y actualizarlo
 * en pantallas_tick(). Ver tft_ui.h para las reglas de los campos.
 */

#ifndef _TFT_PANTALLAS_H_
#define _TFT_PANTALLAS_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"

/* ------------------------------------------------------------------ */
/* Modelo de datos que se muestra en pantalla                          */
/* ------------------------------------------------------------------ */

typedef struct {
  uint32_t segundos;   /* segundos desde el arranque (HAL_GetTick/1000) */
  uint8_t  sw_enc;     /* nivel crudo de SW_ENC: 0 o 1                  */
} pantalla_datos_t;

typedef struct {
  float temp;
  int32_t enc_pos;
} pantalla_stats_t;

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */

/* Dibuja el layout estatico (titulo, rotulos, pie). Llamar una vez. */
void pantallas_init(ili9341_t *lcd);

/* Dibuja el layout estatico (titulo, rotulos, pie). Llamar una vez. */
void pantallas_init_stats(ili9341_t *lcd);

/* Vuelca los datos a los campos (solo RAM) y transmite unicamente las
 * celdas que cambiaron. Llamar desde el bucle principal, NUNCA desde
 * una interrupcion. */
void pantallas_tick(const pantalla_datos_t *d);

void pantallas_stats(const pantalla_stats_t *d);

#endif /* _TFT_PANTALLAS_H_ */
