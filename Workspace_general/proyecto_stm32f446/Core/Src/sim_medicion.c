/*
 * sim_medicion.c
 *
 * Simulador de la medicion: plantilla de un modulo conectado a la
 * interfaz (ver sim_medicion.h). De la interfaz usa solo interfaz.h.
 */

#include "sim_medicion.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "activeobject.h"
#include "interfaz.h"
#include "registro.h"
#include "timeevent.h"

/* Ajustes de esta maquina (PRUEBAS_NUCLEO), como en main.c */
#if defined(__has_include)
#  if __has_include("config_local.h")
#    include "config_local.h"
#  endif
#endif

#define DOS_PI     6.28318531f
#define SIM_COLA   8u

/* Senales propias (cada objeto activo numera las suyas desde SIG_USER) */
enum {
  EV_SIM_INICIAR = SIG_USER,   /* lo publica la operacion iniciar   */
  EV_SIM_DETENER,              /* lo publica la operacion detener   */
  EV_SIM_PASO,                 /* TimeEvent de 100 ms               */
  EV_SIM_TEMPERATURA           /* TimeEvent de 500 ms (Nucleo)      */
};

typedef enum { FIN_RESULTADO = 0, FIN_FUERA_DE_RANGO, FIN_SIN_INDUCTOR } fin_t;

typedef struct {
  const char *nombre;
  fin_t       fin;
  float       l_h;        /* inductor simulado                 */
  float       c_f;        /* capacitor del banco               */
  float       rs_ohm;
} caso_t;

/* Capacitores del banco (provisorios): 10 nF, 1 uF, 10 uF */
static const caso_t k_casos[] = {
  { "47 uH",        FIN_RESULTADO,      47e-6f,  10e-9f, 0.85f },   /* f0 ~ 232 kHz  */
  { "100 uH",       FIN_RESULTADO,      100e-6f, 1e-6f,  0.32f },   /* f0 ~ 15,9 kHz */
  { "10 mH",        FIN_RESULTADO,      10e-3f,  10e-6f, 12.5f },   /* f0 ~ 503 Hz   */
  { "OUT OF RANGE", FIN_FUERA_DE_RANGO, 0.0f,    0.0f,   0.0f  },
  { "NO INDUCTOR",  FIN_SIN_INDUCTOR,   0.0f,    0.0f,   0.0f  },
};
#define N_CASOS  ((uint8_t)(sizeof k_casos / sizeof k_casos[0]))

/* 40 s con lecturas (80 pasos de 500 ms) y 20 s sin, en un ciclo de 60 s */
#define TEMP_PASOS_CICLO       120u
#define TEMP_PASOS_LECTURA     80u
#define TEMP_MIN_C             22.0f
#define TEMP_SUBIDA_C          44.0f

static ActiveObject_t s_ao;
static Event_t        s_cola[SIM_COLA];
static TimeEvent_t    s_te_paso;
static TimeEvent_t    s_te_temp;
static interfaz_med_modo_t s_modo;
static uint8_t        s_caso;
static uint8_t        s_progreso;
static uint8_t        s_temp_paso;

static StateResult_t st_inicial(void * const me, Event_t const e);
static StateResult_t st_reposo(void * const me, Event_t const e);
static StateResult_t st_barriendo(void * const me, Event_t const e);

/* ------------------------------------------------------------------ */
/* Operaciones que se registran en la interfaz: se llaman desde el      */
/* despacho de la interfaz y vuelven enseguida (solo encolan)           */
/* ------------------------------------------------------------------ */
static bool encolar(Event_t e)
{
  if (EventQueue_is_full(&s_ao.m_eventQueue))
    return false;
  ActiveObject_send_event(&s_ao, e);
  return true;
}

static bool op_iniciar(interfaz_med_modo_t modo)
{
  s_modo = modo;
  return encolar(EV_SIM_INICIAR);
}

static void op_detener(void)
{
  (void)encolar(EV_SIM_DETENER);
}

static const interfaz_med_ops_t k_ops = { op_iniciar, op_detener };

/* ------------------------------------------------------------------ */
/* Ayudantes                                                           */
/* ------------------------------------------------------------------ */

/* Lo que calcularia el instrumento con la resonancia del barrido */
static void publicar_caso(const caso_t *c)
{
  switch (c->fin) {
    case FIN_RESULTADO: {
      interfaz_med_resultado_t r;
      const float f0 = 1.0f / (DOS_PI * sqrtf(c->l_h * c->c_f));
      const float w0 = DOS_PI * f0;
      r.f0_hz  = f0;
      r.c_f    = c->c_f;
      r.l_h    = 1.0f / (w0 * w0 * c->c_f);
      r.rs_ohm = c->rs_ohm;
      r.xl_ohm = w0 * r.l_h;
      r.q      = r.xl_ohm / c->rs_ohm;
      (void)interfaz_med_resultado(&r);
      break;
    }
    case FIN_FUERA_DE_RANGO:
      (void)interfaz_med_error(INTERFAZ_MED_FUERA_DE_RANGO);
      break;
    case FIN_SIN_INDUCTOR:
    default:
      (void)interfaz_med_error(INTERFAZ_MED_SIN_INDUCTOR);
      break;
  }
}

/* Un paso de la temperatura simulada (solo se arma con PRUEBAS_NUCLEO) */
static void temperatura_paso(void)
{
  const uint8_t p = s_temp_paso;
  s_temp_paso = (uint8_t)((s_temp_paso + 1u) % TEMP_PASOS_CICLO);
  if (p >= TEMP_PASOS_LECTURA)
    return;                            /* el tramo sin lecturas */
  const uint8_t mitad = (uint8_t)(TEMP_PASOS_LECTURA / 2u);
  const uint8_t k = (p < mitad) ? p : (uint8_t)(TEMP_PASOS_LECTURA - p);
  (void)interfaz_temperatura(TEMP_MIN_C + (TEMP_SUBIDA_C * (float)k) / (float)mitad);
}

/* ------------------------------------------------------------------ */
/* Estados                                                             */
/* ------------------------------------------------------------------ */
static StateResult_t st_inicial(void * const me, Event_t const e)
{
  (void)e;
  return STATEMACHINE_TRANSITION(me, st_reposo);
}

static StateResult_t st_reposo(void * const me, Event_t const e)
{
  switch (e) {
    case EV_SIM_INICIAR:
      return STATEMACHINE_TRANSITION(me, st_barriendo);
    case EV_SIM_TEMPERATURA:
      temperatura_paso();
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();
  }
}

static StateResult_t st_barriendo(void * const me, Event_t const e)
{
  switch (e) {
    case SIG_ENTRY:
      s_progreso = 0u;
      s_caso = (uint8_t)((s_caso + 1u) % N_CASOS);
      registro("SIM medicion: barrido %s, caso %s\r\n",
               (INTERFAZ_MED_CALIDAD == s_modo) ? "Q" : "L", k_casos[s_caso].nombre);
      (void)TimeEvent_delete(&s_te_paso);
      TimeEvent_add(&s_te_paso, &s_ao, SIM_MED_PASO_MS, SIM_MED_PASO_MS);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      (void)TimeEvent_delete(&s_te_paso);
      return STATEMACHINE_HANDLED();
    case EV_SIM_PASO:
      s_progreso = (uint8_t)(s_progreso + SIM_MED_PASO_PORCIENTO);
      if (s_progreso < 100u) {
        (void)interfaz_med_progreso(s_progreso);
        return STATEMACHINE_HANDLED();
      }
      publicar_caso(&k_casos[s_caso]);
      return STATEMACHINE_TRANSITION(me, st_reposo);
    case EV_SIM_INICIAR:                 /* otra medicion: empieza de nuevo */
      return STATEMACHINE_TRANSITION(me, st_barriendo);
    case EV_SIM_DETENER:
      registro("SIM medicion: detenida\r\n");
      return STATEMACHINE_TRANSITION(me, st_reposo);
    case EV_SIM_TEMPERATURA:
      temperatura_paso();
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();
  }
}

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */
void sim_medicion_iniciar(void)
{
  /* si se vuelve a iniciar (tests), primero se sacan de la lista */
  (void)TimeEvent_delete(&s_te_paso);
  (void)TimeEvent_delete(&s_te_temp);
  TimeEvent_constructor(&s_te_paso, EV_SIM_PASO);
  TimeEvent_constructor(&s_te_temp, EV_SIM_TEMPERATURA);
  s_modo = INTERFAZ_MED_INDUCTANCIA;
  s_caso = (uint8_t)(N_CASOS - 1u);    /* la primera medicion usa el caso 0 */
  s_progreso = 0u;
  s_temp_paso = 0u;

  ActiveObject_constructor(&s_ao, st_inicial);
  ActiveObject_start(&s_ao, s_cola, SIM_COLA);
  interfaz_registrar_medicion(&k_ops);
#ifdef PRUEBAS_NUCLEO
  TimeEvent_add(&s_te_temp, &s_ao, SIM_TEMP_PERIODO_MS, SIM_TEMP_PERIODO_MS);
#endif
}

void sim_medicion_despachar(void)
{
  Event_t e;
  while (SIG_NONE != (e = ActiveObject_get_event(&s_ao)))
    ActiveObject_dispatch(&s_ao, e);
}
