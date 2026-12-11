/*
 * ui_formato.c
 *
 * Formato de magnitudes en punto fijo (ver ui_formato.h).
 */

#include "ui_formato.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ili9341_font.h"   /* TFT_MU, TFT_OHM */

/* 10^k para k = -20..20 (una sola multiplicacion para normalizar: menos
 * error que multiplicar por 10 varias veces) */
#define POT_MIN  (-20)
#define POT_MAX  20
static const float k_pot10[POT_MAX - POT_MIN + 1] = {
  1e-20f, 1e-19f, 1e-18f, 1e-17f, 1e-16f, 1e-15f, 1e-14f, 1e-13f, 1e-12f, 1e-11f,
  1e-10f, 1e-9f,  1e-8f,  1e-7f,  1e-6f,  1e-5f,  1e-4f,  1e-3f,  1e-2f,  1e-1f,
  1e0f,
  1e1f,   1e2f,   1e3f,   1e4f,   1e5f,   1e6f,   1e7f,   1e8f,   1e9f,   1e10f,
  1e11f,  1e12f,  1e13f,  1e14f,  1e15f,  1e16f,  1e17f,  1e18f,  1e19f,  1e20f
};
#define POT10(k)  (k_pot10[(k) - POT_MIN])

static void guiones(ui_cantidad_t *q)
{
  strcpy(q->numero, UI_FMT_GUIONES);
  q->unidad[0] = '\0';
}

static const char *prefijo(int p)
{
  switch (p) {
    case -12: return "p";
    case -9:  return "n";
    case -6:  return TFT_MU;
    case -3:  return "m";
    case 3:   return "k";
    case 6:   return "M";
    case 9:   return "G";
    default:  return "";
  }
}

/* piso de a/3 para enteros con signo (C trunca hacia cero) */
static int piso_div3(int a)
{
  return (a >= 0) ? (a / 3) : -((2 - a) / 3);
}

bool ui_fmt_ingenieria(ui_cantidad_t *q, float valor, int8_t exp_min, int8_t exp_max,
                       const char *unidad)
{
  if (NULL == q)
    return false;
  if ((NULL == unidad) || !isfinite(valor) || !(valor > 0.0f) ||
      (valor < POT10(POT_MIN + 3)) || (valor >= POT10(POT_MAX - 3))) {
    guiones(q);
    return false;
  }

  /* e: exponente de la cifra mas significativa (10^e <= valor < 10^(e+1)) */
  int e = 0;
  while ((e < POT_MAX - 4) && (valor >= POT10(e + 1)))
    ++e;
  while ((e > POT_MIN + 3) && (valor < POT10(e)))
    --e;

  /* mantisa entera de 4 cifras, redondeada: valor = mant * 10^(e-3) */
  uint32_t mant = (uint32_t)(valor * POT10(3 - e) + 0.5f);
  if (mant >= 10000u) {          /* 9999,6 -> 10000: pasa a la decada siguiente */
    mant = 1000u;
    ++e;
  }
  if (mant < 1000u)              /* no deberia pasar (error de redondeo) */
    mant = 1000u;

  /* prefijo de ingenieria, limitado a los permitidos */
  int p = 3 * piso_div3(e);
  if (p < exp_min)
    p = exp_min;
  if (p > exp_max)
    p = exp_max;

  int enteras = e - p + 1;       /* cifras antes del punto */
  if ((enteras < 1) || (enteras > 4)) {
    guiones(q);
    return false;
  }
  int decimales = 4 - enteras;
  static const uint32_t div[4] = { 1u, 10u, 100u, 1000u };

  char tmp[24];
  if (decimales > 0)
    snprintf(tmp, sizeof tmp, "%lu.%0*lu",
             (unsigned long)(mant / div[decimales]), decimales,
             (unsigned long)(mant % div[decimales]));
  else
    snprintf(tmp, sizeof tmp, "%lu", (unsigned long)mant);
  size_t largo = strlen(tmp);
  if (largo > UI_FMT_MAX_NUMERO) {   /* no pasa: 4 cifras y a lo sumo un punto */
    guiones(q);
    return false;
  }
  memcpy(q->numero, tmp, largo + 1u);
  snprintf(q->unidad, sizeof q->unidad, "%s%s", prefijo(p), unidad);
  return true;
}

/* "numero unidad" o guiones */
static void completo(char *dst, size_t n, float v, int8_t emin, int8_t emax, const char *unidad)
{
  ui_cantidad_t q;
  if ((NULL == dst) || (0u == n))
    return;
  if (ui_fmt_ingenieria(&q, v, emin, emax, unidad))
    snprintf(dst, n, "%s %s", q.numero, q.unidad);
  else
    snprintf(dst, n, "%s", UI_FMT_GUIONES);
}

void ui_fmt_inductancia(char *dst, size_t n, float henrios)
{
  completo(dst, n, henrios, -9, 0, "H");
}

void ui_fmt_frecuencia(char *dst, size_t n, float hz)
{
  completo(dst, n, hz, 0, 6, "Hz");
}

void ui_fmt_resistencia(char *dst, size_t n, float ohm)
{
  completo(dst, n, ohm, -3, 0, TFT_OHM);
}

void ui_fmt_reactancia(char *dst, size_t n, float ohm)
{
  completo(dst, n, ohm, -3, 3, TFT_OHM);
}

void ui_fmt_capacidad(char *dst, size_t n, float faradios)
{
  completo(dst, n, faradios, -12, -6, "F");
}

void ui_fmt_q(char *dst, size_t n, float q)
{
  ui_cantidad_t c;
  if ((NULL == dst) || (0u == n))
    return;
  if (isfinite(q) && (q > 0.0f) && (q < 1.0f)) {
    uint32_t mil = (uint32_t)(q * 1000.0f + 0.5f);   /* 3 decimales */
    if (mil >= 1000u)
      snprintf(dst, n, "1.000");
    else
      snprintf(dst, n, "0.%03lu", (unsigned long)mil);
    return;
  }
  if (ui_fmt_ingenieria(&c, q, 0, 0, ""))
    snprintf(dst, n, "%s", c.numero);
  else
    snprintf(dst, n, "%s", UI_FMT_GUIONES);
}

void ui_fmt_amplitud(char *dst, size_t n, uint16_t mvpp)
{
  if ((NULL == dst) || (0u == n))
    return;
  uint32_t dv = ((uint32_t)mvpp + 50u) / 100u;      /* decimas de volt */
  snprintf(dst, n, "%lu.%lu Vpp", (unsigned long)(dv / 10u), (unsigned long)(dv % 10u));
}

void ui_fmt_offset(char *dst, size_t n, int16_t mv)
{
  if ((NULL == dst) || (0u == n))
    return;
  /* redondeo a la decima, simetrico (la mitad se aleja del cero) */
  int32_t a = (mv < 0) ? -(int32_t)mv : (int32_t)mv;
  uint32_t dv = ((uint32_t)a + 50u) / 100u;
  char signo = (0u == dv) ? ' ' : ((mv < 0) ? '-' : '+');
  snprintf(dst, n, "%c%lu.%lu V", signo, (unsigned long)(dv / 10u), (unsigned long)(dv % 10u));
}

void ui_fmt_frec_gen(char *dst, size_t n, uint32_t hz)
{
  if ((NULL == dst) || (0u == n))
    return;
  snprintf(dst, n, "%lu Hz", (unsigned long)hz);
}

void ui_fmt_ajuste(char *dst, size_t n, const interfaz_ajuste_def_t *d, int32_t v)
{
  if ((NULL == dst) || (0u == n))
    return;
  if ((NULL == d) || (d->paso <= 0) || (v < d->minimo) || (v > d->maximo) ||
      (0 != (v - d->minimo) % d->paso)) {
    snprintf(dst, n, "%s", UI_FMT_GUIONES);
    return;
  }
  if (NULL != d->textos)
    snprintf(dst, n, "%s", d->textos[(v - d->minimo) / d->paso]);
  else if ((NULL != d->unidad) && ('\0' != d->unidad[0]))
    snprintf(dst, n, "%ld %s", (long)v, d->unidad);
  else
    snprintf(dst, n, "%ld", (long)v);
}
