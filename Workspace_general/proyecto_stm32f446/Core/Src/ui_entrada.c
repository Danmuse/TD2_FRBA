/*
 * ui_entrada.c
 *
 * Encoder, pulsador y terminal -> entradas de la interfaz (ver
 * ui_entrada.h).
 */

#include "ui_entrada.h"

#include <stddef.h>

#include "main.h"            /* SW_ENC_Pin, SW_ENC_GPIO_Port, PRIMASK */
#include "rotaryEncoder.h"
#include "ui_config.h"

/* Centro del rango del driver (0..100): la posicion vuelve aca en cada
 * muestra */
#define ENC_CENTRO  50

#if UI_TERMINAL
extern UART_HandleTypeDef huart2;
static uint8_t s_term_ultimo;
#endif

static bool     s_enc_ref;        /* ya se tomo la referencia          */
static int32_t  s_enc_acum;       /* cuentas que todavia no son paso   */

static bool     s_crudo;          /* ultimo nivel leido (apretado)     */
static uint32_t s_t_crudo;        /* desde cuando no cambia            */
static bool     s_estable;        /* nivel despues del antirrebote     */
#if UI_PULSADOR_B1
static uint32_t s_b1_t0;          /* cuando se apreto                  */
static bool     s_b1_larga;       /* ya se emitio PULSAR (o no cuenta) */
#endif

static bool leer_apretado(void)
{
  const GPIO_PinState n = HAL_GPIO_ReadPin(SW_ENC_GPIO_Port, SW_ENC_Pin);
#if UI_PULSADOR_ACTIVO_BAJO
  return GPIO_PIN_RESET == n;
#else
  return GPIO_PIN_SET == n;
#endif
}

void ui_entrada_iniciar(uint32_t ahora_ms)
{
  s_enc_ref = false;
  s_enc_acum = 0;
  s_crudo = leer_apretado();
  s_estable = s_crudo;
  s_t_crudo = ahora_ms;
#if UI_PULSADOR_B1
  s_b1_t0 = ahora_ms;
  s_b1_larga = s_estable;   /* arranco apretado: esa pulsacion no cuenta */
#endif
#if UI_TERMINAL
  s_term_ultimo = 0u;
#endif
}

static void emitir(interfaz_entrada_t e, interfaz_entrada_t ev[], uint8_t *n, uint8_t max)
{
  if (*n < max)
    ev[(*n)++] = e;
}

/* Diferencia de posicion desde la muestra anterior */
static int32_t encoder_delta(void)
{
  const uint32_t primask = __get_PRIMASK();
  __disable_irq();
  const int32_t pos = RotaryEncoder_GetPosition(&g_encoder);
  RotaryEncoder_SetPosition(&g_encoder, ENC_CENTRO);
  const bool centrado = (ENC_CENTRO == RotaryEncoder_GetPosition(&g_encoder));
  __set_PRIMASK(primask);
  if (!centrado) {
    /* el rango no incluye el centro (sin RotaryEncoder_Init: 0..0): no
     * hay giro que medir; cuando lo incluya, se toma la referencia */
    s_enc_ref = false;
    return 0;
  }
  if (!s_enc_ref) {
    s_enc_ref = true;
    return 0;
  }
  return pos - ENC_CENTRO;
}

static void encoder(interfaz_entrada_t ev[], uint8_t *n, uint8_t max)
{
  s_enc_acum += encoder_delta();
  while ((*n < max) && ((s_enc_acum >= UI_ENCODER_PASOS_POR_DETENTE) ||
                        (s_enc_acum <= -UI_ENCODER_PASOS_POR_DETENTE))) {
    const bool resta = s_enc_acum < 0;
    s_enc_acum += resta ? UI_ENCODER_PASOS_POR_DETENTE : -UI_ENCODER_PASOS_POR_DETENTE;
    /* por defecto el giro horario suma (ver UI_ENCODER_INVERTIR) */
    const bool horario = UI_ENCODER_INVERTIR ? resta : !resta;
    emitir(horario ? INTERFAZ_GIRO_HORARIO : INTERFAZ_GIRO_ANTIHORARIO, ev, n, max);
  }
}

/* Como mucho una entrada por muestra; se llama primero, asi siempre
 * tiene lugar */
static void pulsador(uint32_t ahora, interfaz_entrada_t ev[], uint8_t *n, uint8_t max)
{
  const bool crudo = leer_apretado();
  if (crudo != s_crudo) {
    s_crudo = crudo;
    s_t_crudo = ahora;
  }
#if UI_PULSADOR_B1
  /* antes que el flanco: si se suelta justo al cumplir UI_B1_LARGA_MS,
   * tambien es larga */
  if (s_estable && !s_b1_larga && ((uint32_t)(ahora - s_b1_t0) >= UI_B1_LARGA_MS)) {
    s_b1_larga = true;
    emitir(INTERFAZ_PULSAR, ev, n, max);           /* larga */
    return;
  }
#endif
  if ((crudo != s_estable) && ((uint32_t)(ahora - s_t_crudo) >= UI_ANTIRREBOTE_MS)) {
    s_estable = crudo;
#if UI_PULSADOR_B1
    if (s_estable) {
      s_b1_t0 = ahora;
      s_b1_larga = false;
    } else if (!s_b1_larga) {
      emitir(INTERFAZ_GIRO_HORARIO, ev, n, max);   /* corta */
    }
#else
    if (s_estable)
      emitir(INTERFAZ_PULSAR, ev, n, max);
#endif
  }
}

#if UI_TERMINAL
static void terminal(interfaz_entrada_t ev[], uint8_t *n, uint8_t max)
{
  uint8_t c;
  while ((*n < max) && (HAL_OK == HAL_UART_Receive(&huart2, &c, 1u, 0u))) {
    if (('a' == c) || ('A' == c))
      emitir(INTERFAZ_GIRO_ANTIHORARIO, ev, n, max);
    else if (('d' == c) || ('D' == c))
      emitir(INTERFAZ_GIRO_HORARIO, ev, n, max);
    else if (('\r' == c) || (('\n' == c) && ('\r' != s_term_ultimo)))
      emitir(INTERFAZ_PULSAR, ev, n, max);
    s_term_ultimo = c;
  }
}
#endif

uint8_t ui_entrada_muestrear(uint32_t ahora_ms, interfaz_entrada_t ev[], uint8_t max)
{
  uint8_t n = 0u;
  if ((NULL == ev) || (0u == max))
    return 0u;
  pulsador(ahora_ms, ev, &n, max);   /* un flanco no se puede postergar */
#if UI_TERMINAL
  terminal(ev, &n, max);             /* lo que no entra queda en la UART  */
#endif
  encoder(ev, &n, max);              /* lo que no entra queda acumulado   */
  return n;
}
