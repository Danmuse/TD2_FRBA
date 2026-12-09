/*
 * srv_bateria.c
 *
 * Servicio de la bateria (ver srv_bateria.h): lineas reales en la placa,
 * simulacion con PRUEBAS_NUCLEO; registro por USART2 en los dos casos.
 */

#include "srv_bateria.h"

#include <stddef.h>
#include <stdio.h>

#include "main.h"
#include "ui_config.h"   /* config_local.h: PRUEBAS_NUCLEO */

extern UART_HandleTypeDef huart2;

/* Una linea de ~90 caracteres a 115200 baudios tarda ~8 ms */
#define SRV_BAT_UART_TIMEOUT_MS  20u

#define SIN_REGISTRO  0xFFu   /* ninguna lectura registrada todavia */

static uint8_t s_registradas = SIN_REGISTRO;

uint8_t srv_bat_decodificar(uint8_t lineas)
{
  uint8_t nivel = 0u;
  while ((nivel < SRV_BAT_NIVEL_MAX) && (0u != (lineas & (1u << nivel))))
    ++nivel;
  return nivel;
}

#ifdef PRUEBAS_NUCLEO

/* Simulacion: 4, 3, 2, 1, 0 barras y cargando, un paso cada 5 s, con las
 * lineas como las leeria el MCU */
#define PASOS_SIM  6u

uint8_t srv_bat_lineas(void)
{
  uint8_t p = (uint8_t)((HAL_GetTick() / SRV_BAT_SIM_PASO_MS) % PASOS_SIM);
  if (p > SRV_BAT_NIVEL_MAX)
    return SRV_BAT_LINEA_CH_BT;   /* adaptador: el indicador sin alimentacion */
  return (uint8_t)((1u << (SRV_BAT_NIVEL_MAX - p)) - 1u);   /* codigo termometro */
}

#else

static uint8_t leer(GPIO_TypeDef *puerto, uint16_t pin)
{
  return (GPIO_PIN_SET == HAL_GPIO_ReadPin(puerto, pin)) ? 1u : 0u;
}

uint8_t srv_bat_lineas(void)
{
  return (uint8_t)(leer(BT_25_GPIO_Port, BT_25_Pin) |
                   (leer(BT_50_GPIO_Port, BT_50_Pin) << 1) |
                   (leer(BT_75_GPIO_Port, BT_75_Pin) << 2) |
                   (leer(BT_100_GPIO_Port, BT_100_Pin) << 3) |
                   (leer(CH_BT_GPIO_Port, CH_BT_Pin) << 4));
}

#endif

static unsigned bit(uint8_t lineas, uint8_t mascara)
{
  return (0u != (lineas & mascara)) ? 1u : 0u;
}

static void registrar(const srv_bat_lectura_t *l, bool inicio)
{
  char linea[112];
  int n = snprintf(linea, sizeof linea,
                   "BAT %s t=%lu ms: CH_BT=%u BT_25=%u BT_50=%u BT_75=%u BT_100=%u -> nivel %u%s\r\n",
                   inicio ? "inicio" : "cambio", (unsigned long)HAL_GetTick(),
                   bit(l->lineas, SRV_BAT_LINEA_CH_BT), bit(l->lineas, 0x01u), bit(l->lineas, 0x02u),
                   bit(l->lineas, 0x04u), bit(l->lineas, 0x08u), (unsigned)l->nivel,
                   l->cargando ? ", cargando" : "");
  if (n <= 0)
    return;
  if ((size_t)n >= sizeof linea)
    n = (int)sizeof linea - 1;
  (void)HAL_UART_Transmit(&huart2, (const uint8_t *)linea, (uint16_t)n, SRV_BAT_UART_TIMEOUT_MS);
}

void srv_bat_iniciar(void)
{
  s_registradas = SIN_REGISTRO;
}

void srv_bat_leer(srv_bat_lectura_t *l)
{
  if (NULL == l)
    return;
  l->lineas   = srv_bat_lineas();
  l->nivel    = srv_bat_decodificar(l->lineas & SRV_BAT_LINEAS_NIVEL);
  l->cargando = (0u != (l->lineas & SRV_BAT_LINEA_CH_BT));
  if (l->lineas != s_registradas) {
    registrar(l, SIN_REGISTRO == s_registradas);
    s_registradas = l->lineas;
  }
}
