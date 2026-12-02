/*
 * tft_diagnostico.h
 *
 * Pantalla de diagnostico de Danmuse: temperatura (MCP9808) y posicion
 * del encoder. Sirve para probar esos drivers en la placa. Se usa EN
 * LUGAR de la interfaz solo con UI_PANTALLA_DIAGNOSTICO = 1 (ui_config.h);
 * con la macro en 0 (por defecto) no se compila.
 *
 * Codigo de Danmuse movido sin cambios desde tft_pantallas (pantallas_*)
 * y tft_app (tft_app_statistics).
 */

#ifndef _TFT_DIAGNOSTICO_H_
#define _TFT_DIAGNOSTICO_H_

#include <stdint.h>

#include "ili9341.h"
#include "ui_config.h"

#if UI_PANTALLA_DIAGNOSTICO

typedef struct {
  float temp;
  int32_t enc_pos;
} pantalla_stats_t;

/* Dibuja el layout estatico (titulo, rotulos, pie). Llamar una vez. */
void pantallas_init_stats(ili9341_t *lcd);

void pantallas_stats(const pantalla_stats_t *d);

#endif /* UI_PANTALLA_DIAGNOSTICO */

#endif /* _TFT_DIAGNOSTICO_H_ */
