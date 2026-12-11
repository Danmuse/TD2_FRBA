/*
 * ui_valores.c
 *
 * Valores del generador y de los ajustes (ver ui_valores.h).
 */

#include "ui_valores.h"

#include <stddef.h>

#include "ui_config.h"

static int32_t limitar(int32_t v, int32_t min, int32_t max)
{
  return (v < min) ? min : ((v > max) ? max : v);
}

/* v + dir * paso, frenado en [min, max] */
static int32_t paso(int32_t v, int32_t paso, int8_t dir, int32_t min, int32_t max)
{
  v = limitar(v, min, max);
  if (dir > 0)
    v = (v > max - paso) ? max : v + paso;
  else if (dir < 0)
    v = (v < min + paso) ? min : v - paso;
  return v;
}

void ui_val_config_inicial(interfaz_gen_config_t *cfg, uint8_t *exponente)
{
  if (NULL != cfg) {
    cfg->forma         = INTERFAZ_GEN_SENO;
    cfg->frecuencia_hz = UI_GEN_INICIAL_FRECUENCIA_HZ;
    cfg->amplitud_mvpp = UI_GEN_INICIAL_AMPLITUD_MVPP;
    cfg->offset_mv     = UI_GEN_INICIAL_OFFSET_MV;
  }
  if (NULL != exponente)
    *exponente = UI_GEN_INICIAL_EXPONENTE;
}

interfaz_gen_forma_t ui_val_forma(interfaz_gen_forma_t forma, int8_t dir)
{
  const unsigned n = (unsigned)INTERFAZ_GEN_FORMAS;
  unsigned f = ((unsigned)forma < n) ? (unsigned)forma : 0u;
  if (dir > 0)
    f = (f + 1u) % n;
  else if (dir < 0)
    f = (f + n - 1u) % n;
  return (interfaz_gen_forma_t)f;
}

uint8_t ui_val_exponente(uint8_t exponente, int8_t dir)
{
  return (uint8_t)paso(exponente, 1, dir, 0, (int32_t)UI_GEN_EXPONENTE_MAX);
}

uint16_t ui_val_amplitud(uint16_t mvpp, int8_t dir)
{
  return (uint16_t)paso(mvpp, (int32_t)UI_GEN_AMPLITUD_PASO_MVPP, dir,
                        (int32_t)INTERFAZ_GEN_AMPL_MIN_MVPP, (int32_t)INTERFAZ_GEN_AMPL_MAX_MVPP);
}

int16_t ui_val_offset(int16_t mv, int8_t dir)
{
  return (int16_t)paso(mv, UI_GEN_OFFSET_PASO_MV, dir, INTERFAZ_GEN_OFFSET_MIN_MV,
                       INTERFAZ_GEN_OFFSET_MAX_MV);
}

uint32_t ui_val_frecuencia(uint32_t hz, uint8_t exponente, int8_t dir)
{
  int32_t p = 1;
  for (uint8_t i = 0u; (i < exponente) && (i < UI_GEN_EXPONENTE_MAX); ++i)
    p *= 10;
  /* 1 MHz entra en int32_t */
  const int32_t v = (hz > INTERFAZ_GEN_FREC_MAX_HZ) ? (int32_t)INTERFAZ_GEN_FREC_MAX_HZ : (int32_t)hz;
  return (uint32_t)paso(v, p, dir, (int32_t)INTERFAZ_GEN_FREC_MIN_HZ, (int32_t)INTERFAZ_GEN_FREC_MAX_HZ);
}

int32_t ui_val_ajuste(const interfaz_ajuste_def_t *d, int32_t v, int8_t dir)
{
  if ((NULL == d) || (d->paso <= 0))
    return v;
  return paso(v, d->paso, dir, d->minimo, d->maximo);
}
