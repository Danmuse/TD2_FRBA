/*
 * stub_generador.c
 *
 * Generador simulado (ver stub_generador.h). De la interfaz usa solo
 * interfaz.h.
 */

#include "stub_generador.h"

#include <stdbool.h>
#include <stddef.h>

#include "interfaz.h"
#include "registro.h"

static const char *nombre_forma(interfaz_gen_forma_t f)
{
  switch (f) {
    case INTERFAZ_GEN_SENO:       return "SINE";
    case INTERFAZ_GEN_CUADRADA:   return "SQUARE";
    case INTERFAZ_GEN_TRIANGULAR: return "TRIANGLE";
    default:                      return "?";
  }
}

static void registrar_cfg(const char *op, const interfaz_gen_config_t *cfg)
{
  registro("GEN %s: %s %lu Hz %u mVpp %d mV\r\n", op, nombre_forma(cfg->forma),
           (unsigned long)cfg->frecuencia_hz, (unsigned)cfg->amplitud_mvpp, (int)cfg->offset_mv);
}

static bool op_aplicar(const interfaz_gen_config_t *cfg)
{
  if (NULL == cfg)
    return false;
  registrar_cfg("aplicar", cfg);
  return true;
}

static bool op_encender(const interfaz_gen_config_t *cfg)
{
  if (NULL == cfg)
    return false;
  registrar_cfg("encender", cfg);
  return true;
}

static bool op_apagar(void)
{
  registro("GEN apagar\r\n");
  return true;
}

static const interfaz_gen_ops_t k_ops = { op_aplicar, op_encender, op_apagar };

void stub_generador_iniciar(void)
{
  interfaz_registrar_generador(&k_ops);
  registro("GEN stub registrado (apagado)\r\n");
}
