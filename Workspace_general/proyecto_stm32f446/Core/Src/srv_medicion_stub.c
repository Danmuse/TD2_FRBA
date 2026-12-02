/*
 * srv_medicion_stub.c
 *
 * Stub del servicio de medicion (ver srv_medicion.h): simula un barrido
 * de SRV_MED_BARRIDO_MS y, en cada repeticion, rota entre varios casos
 * para probar el autorrango y todos los estados de la interfaz. Los
 * resultados se calculan con las formulas reales: a partir de L y del
 * capacitor del banco se obtiene f0 (la resonancia que encontraria el
 * barrido), y de f0 se vuelve a calcular L = 1 / ((2 pi f0)^2 C) y
 * Q = 2 pi f0 L / Rs. Solo float (nunca double).
 */

#include "srv_medicion.h"

#include <math.h>

#include "main.h"   /* HAL_GetTick */

#define SRV_MED_BARRIDO_MS  2000u
#define DOS_PI              6.28318531f

typedef struct {
  srv_med_estado_t final;    /* como termina el barrido               */
  float l_h;                 /* inductor simulado                     */
  float c_f;                 /* capacitor del banco                   */
  float rs_ohm;
} caso_t;

/* Capacitores del banco (provisorios): 1 nF, 10 nF, 1 uF, 10 uF */
static const caso_t k_casos[] = {
  { SRV_MED_LISTO,          47e-6f,  10e-9f, 0.85f },   /* f0 ~ 232 kHz */
  { SRV_MED_LISTO,          100e-6f, 1e-6f,  0.32f },   /* f0 ~ 15,9 kHz */
  { SRV_MED_LISTO,          10e-3f,  10e-6f, 12.5f },   /* f0 ~ 503 Hz   */
  { SRV_MED_FUERA_DE_RANGO, 0.0f,    0.0f,   0.0f  },
  { SRV_MED_SIN_INDUCTOR,   0.0f,    0.0f,   0.0f  },
};
#define N_CASOS  (sizeof k_casos / sizeof k_casos[0])

static bool     s_activa = false;
static uint32_t s_t0 = 0u;
static uint8_t  s_caso = N_CASOS - 1u;   /* el primer iniciar usa el caso 0 */

void srv_med_iniciar(void)
{
  s_caso = (uint8_t)((s_caso + 1u) % N_CASOS);
  s_t0 = HAL_GetTick();
  s_activa = true;
}

void srv_med_detener(void)
{
  s_activa = false;
}

srv_med_estado_t srv_med_estado(uint8_t *progreso)
{
  if (!s_activa) {
    if (NULL != progreso)
      *progreso = 0u;
    return SRV_MED_INACTIVO;
  }
  uint32_t t = (uint32_t)(HAL_GetTick() - s_t0);
  if (t < SRV_MED_BARRIDO_MS) {
    if (NULL != progreso)
      *progreso = (uint8_t)((t * 100u) / SRV_MED_BARRIDO_MS);
    return SRV_MED_BARRIENDO;
  }
  if (NULL != progreso)
    *progreso = 100u;
  return k_casos[s_caso].final;
}

bool srv_med_resultado(srv_med_resultado_t *r)
{
  if ((NULL == r) || (SRV_MED_LISTO != srv_med_estado(NULL)))
    return false;
  const caso_t *c = &k_casos[s_caso];
  /* resonancia que encontraria el barrido */
  float f0 = 1.0f / (DOS_PI * sqrtf(c->l_h * c->c_f));
  /* lo que calcula el instrumento a partir de f0 y del capacitor */
  float w0 = DOS_PI * f0;
  r->f0_hz  = f0;
  r->c_f    = c->c_f;
  r->l_h    = 1.0f / (w0 * w0 * c->c_f);
  r->rs_ohm = c->rs_ohm;
  r->q      = w0 * r->l_h / c->rs_ohm;
  return true;
}
