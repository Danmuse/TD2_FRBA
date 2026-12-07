/*
 * srv_bateria.c
 *
 * Servicio de la bateria (ver srv_bateria.h): lineas reales en la placa,
 * simulacion con PRUEBAS_NUCLEO.
 */

#include "srv_bateria.h"

#include "main.h"
#include "ui_config.h"   /* config_local.h: PRUEBAS_NUCLEO */

uint8_t srv_bat_decodificar(uint8_t lineas)
{
  uint8_t nivel = 0u;
  while ((nivel < SRV_BAT_NIVEL_MAX) && (0u != (lineas & (1u << nivel))))
    ++nivel;
  return nivel;
}

#ifdef PRUEBAS_NUCLEO

/* Simulacion: 4, 3, 2, 1, 0 barras y cargando, un paso cada 5 s */
#define PASOS_SIM  6u

static uint8_t paso_sim(void)
{
  return (uint8_t)((HAL_GetTick() / SRV_BAT_SIM_PASO_MS) % PASOS_SIM);
}

uint8_t srv_bat_nivel(void)
{
  uint8_t p = paso_sim();
  return (p < 5u) ? (uint8_t)(SRV_BAT_NIVEL_MAX - p) : 0u;   /* cargando: las lineas leen 0 */
}

bool srv_bat_cargando(void)
{
  return (5u == paso_sim());
}

#else

static uint8_t leer(GPIO_TypeDef *puerto, uint16_t pin)
{
  return (GPIO_PIN_SET == HAL_GPIO_ReadPin(puerto, pin)) ? 1u : 0u;
}

uint8_t srv_bat_nivel(void)
{
  uint8_t lineas = (uint8_t)(leer(BT_25_GPIO_Port, BT_25_Pin) |
                             (leer(BT_50_GPIO_Port, BT_50_Pin) << 1) |
                             (leer(BT_75_GPIO_Port, BT_75_Pin) << 2) |
                             (leer(BT_100_GPIO_Port, BT_100_Pin) << 3));
  return srv_bat_decodificar(lineas);
}

bool srv_bat_cargando(void)
{
  return 1u == leer(CH_BT_GPIO_Port, CH_BT_Pin);
}

#endif
