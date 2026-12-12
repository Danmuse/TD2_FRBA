/*
 * app.c
 *
 * Composicion y planificador (ver app.h).
 */

#include "app.h"

#include <stdint.h>

#include "main.h"           /* HAL_GetTick */
#include "tft_app.h"
#include "timeevent.h"
#include "ui_config.h"

#if !UI_PANTALLA_DIAGNOSTICO
#include "sim_medicion.h"
#include "srv_bateria.h"
#include "stub_ajustes.h"
#include "stub_generador.h"
#include "tft_img_flash.h"
#include "ui_maquina.h"
#endif

/* Despacho de un objeto activo: saca y procesa todos sus eventos */
typedef void (*app_despacho_t)(void);

#define APP_DESPACHOS_MAX  8u

static app_despacho_t s_despacho[APP_DESPACHOS_MAX];
static uint8_t        s_n;
static uint32_t       s_ms;      /* ultimo ms procesado */

#if !UI_PANTALLA_DIAGNOSTICO
static void registrar(app_despacho_t d)
{
  if (s_n < APP_DESPACHOS_MAX)
    s_despacho[s_n++] = d;
}
#endif

void app_iniciar(void)
{
  s_n = 0u;
  tft_app_init();                      /* el LCD (y la pantalla de diagnostico) */
#if !UI_PANTALLA_DIAGNOSTICO
  (void)tft_img_flash_iniciar();       /* las imagenes de la W25Q128, antes del splash */
  ui_maquina_iniciar(tft_app_lcd());   /* NULL: la interfaz funciona igual, sin dibujar */
  registrar(ui_maquina_despachar);

  /* modulos: clientes de interfaz.h */
  sim_medicion_iniciar();
  registrar(sim_medicion_despachar);
  stub_generador_iniciar();
  stub_ajustes_iniciar();
  srv_bat_iniciar();
  registrar(srv_bat_despachar);
#endif
  s_ms = HAL_GetTick();
}

void app_tick(void)
{
  const uint32_t ahora = HAL_GetTick();
  while (s_ms != ahora) {
    ++s_ms;
    TimeEvent_run_iteration();
    for (uint8_t i = 0u; i < s_n; ++i)
      s_despacho[i]();
  }
}
