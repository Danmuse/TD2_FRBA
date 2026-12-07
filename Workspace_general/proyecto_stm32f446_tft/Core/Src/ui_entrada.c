/*
 * ui_entrada.c
 *
 * Pulsador SW_ENC -> eventos (ver ui_entrada.h).
 */

#include "ui_entrada.h"

#include "main.h"        /* SW_ENC_Pin, SW_ENC_GPIO_Port */
#include "ui_config.h"

#define AVISO_LARGO      0x01u
#define AVISO_MUY_LARGO  0x02u

void ui_pulsador_iniciar(ui_pulsador_t *p, bool apretado, uint32_t ahora)
{
  if (NULL == p)
    return;
  p->estable    = false;
  p->crudo      = apretado;
  p->t_crudo    = ahora;
  p->t_apretado = ahora;
  p->avisos     = 0u;
}

uint8_t ui_pulsador_paso(ui_pulsador_t *p, bool apretado, uint32_t ahora)
{
  uint8_t ev = 0u;

  if (NULL == p)
    return 0u;

  if (apretado != p->crudo) {
    p->crudo   = apretado;
    p->t_crudo = ahora;
  }

  /* Antirrebote por nivel (resta sin signo: sobrevive a la vuelta del
   * tick a los 49,7 dias) */
  if ((p->crudo != p->estable) &&
      ((uint32_t)(ahora - p->t_crudo) >= UI_ANTIRREBOTE_MS)) {
    p->estable = p->crudo;
    if (p->estable) {
      p->t_apretado = p->t_crudo;
      p->avisos = 0u;
      ev |= UI_PULS_APRETADO;
    } else {
      uint32_t d = (uint32_t)(p->t_crudo - p->t_apretado);
      if (d >= UI_PULSACION_MUY_LARGA_MS)
        ev |= UI_PULS_MUY_LARGA;
      else if (d >= UI_PULSACION_LARGA_MS)
        ev |= UI_PULS_LARGA;
      else
        ev |= UI_PULS_CORTA;
    }
  }

  /* Umbrales mientras sigue apretado, sin un soltar pendiente */
  if (p->estable && p->crudo) {
    uint32_t t = (uint32_t)(ahora - p->t_apretado);
    if ((0u == (p->avisos & AVISO_LARGO)) && (t >= UI_PULSACION_LARGA_MS)) {
      p->avisos |= AVISO_LARGO;
      ev |= UI_PULS_UMBRAL_LARGO;
    }
    if ((0u == (p->avisos & AVISO_MUY_LARGO)) && (t >= UI_PULSACION_MUY_LARGA_MS)) {
      p->avisos |= AVISO_MUY_LARGO;
      ev |= UI_PULS_UMBRAL_MUY_LARGO;
    }
  }
  return ev;
}

uint32_t ui_pulsador_ms_apretado(const ui_pulsador_t *p, uint32_t ahora)
{
  if ((NULL == p) || !p->estable || !p->crudo)
    return 0u;
  return (uint32_t)(ahora - p->t_apretado);
}

/* ------------------------------------------------------------------ */
/* Muestreo del pin                                                    */
/* ------------------------------------------------------------------ */

static ui_pulsador_t s_pulsador;

static bool leer_apretado(void)
{
  GPIO_PinState n = HAL_GPIO_ReadPin(SW_ENC_GPIO_Port, SW_ENC_Pin);
#if UI_PULSADOR_ACTIVO_BAJO
  return (GPIO_PIN_RESET == n);   /* Nucleo: B1 a GND */
#else
  return (GPIO_PIN_SET == n);     /* placa: cierra a 3V3 */
#endif
}

void ui_entrada_iniciar(uint32_t ahora)
{
  ui_pulsador_iniciar(&s_pulsador, leer_apretado(), ahora);
}

uint8_t ui_entrada_muestrear(uint32_t ahora)
{
  return ui_pulsador_paso(&s_pulsador, leer_apretado(), ahora);
}

uint32_t ui_entrada_ms_apretado(uint32_t ahora)
{
  return ui_pulsador_ms_apretado(&s_pulsador, ahora);
}
