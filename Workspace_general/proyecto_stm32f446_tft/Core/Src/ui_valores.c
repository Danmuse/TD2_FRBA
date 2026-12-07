/*
 * ui_valores.c
 *
 * Valores del generador (ver ui_valores.h).
 */

#include "ui_valores.h"

#include <stddef.h>

#include "ui_config.h"

void ui_val_config_inicial(srv_gen_config_t *cfg)
{
  if (NULL == cfg)
    return;
  cfg->forma         = SRV_GEN_SENO;
  cfg->frecuencia_hz = UI_GEN_INICIAL_FRECUENCIA_HZ;
  cfg->exponente     = UI_GEN_INICIAL_EXPONENTE;
  cfg->amplitud_mvpp = UI_GEN_INICIAL_AMPLITUD_MVPP;
  cfg->offset_mv     = UI_GEN_INICIAL_OFFSET_MV;
}

srv_gen_forma_t ui_val_forma_siguiente(srv_gen_forma_t forma)
{
  return (srv_gen_forma_t)(((unsigned)forma + 1u) % (unsigned)SRV_GEN_FORMAS);
}

uint8_t ui_val_exponente_siguiente(uint8_t exponente)
{
  return (exponente >= UI_GEN_EXPONENTE_MAX) ? 0u : (uint8_t)(exponente + 1u);
}

uint16_t ui_val_amplitud_siguiente(uint16_t mvpp)
{
  uint32_t v = (uint32_t)mvpp + UI_GEN_AMPLITUD_PASO_MVPP;
  if ((v > UI_GEN_AMPLITUD_MAX_MVPP) || (mvpp < UI_GEN_AMPLITUD_MIN_MVPP))
    v = UI_GEN_AMPLITUD_MIN_MVPP;
  return (uint16_t)v;
}

int16_t ui_val_offset_siguiente(int16_t mv)
{
  int32_t v = (int32_t)mv + UI_GEN_OFFSET_PASO_MV;
  if ((v > UI_GEN_OFFSET_MAX_MV) || (mv < UI_GEN_OFFSET_MIN_MV))
    v = UI_GEN_OFFSET_MIN_MV;
  return (int16_t)v;
}

uint32_t ui_val_frecuencia_siguiente(uint32_t hz, uint8_t exponente)
{
  uint32_t paso = 1u;
  for (uint8_t i = 0u; (i < exponente) && (i < UI_GEN_EXPONENTE_MAX); ++i)
    paso *= 10u;
  if ((hz < UI_GEN_FRECUENCIA_MIN_HZ) || (hz > UI_GEN_FRECUENCIA_MAX_HZ - paso))
    return UI_GEN_FRECUENCIA_MIN_HZ;   /* paso el maximo: vuelve al minimo */
  return hz + paso;
}
