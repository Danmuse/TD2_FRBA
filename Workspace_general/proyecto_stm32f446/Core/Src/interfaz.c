/*
 * interfaz.c
 *
 * Datos de la API de la interfaz (ver interfaz.h e interfaz_interno.h):
 * buzones, operaciones registradas y getters. El objeto activo que los
 * muestra esta en ui_maquina.c.
 */

#include "interfaz.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#include "interfaz_interno.h"
#include "main.h"          /* HAL_GetTick, PRIMASK (CMSIS) */
#include "ui_config.h"     /* UI_COLA_RESERVA */
#include "ui_eventos.h"

/* Rango que acepta interfaz_temperatura (el del MCP9808) */
#define TEMP_MIN_C  (-40.0f)
#define TEMP_MAX_C  (125.0f)

typedef struct {
  bool                     en_curso;
  bool                     hay_progreso;
  uint8_t                  progreso;
  interfaz_med_dato_t      fin;            /* NADA, RESULTADO o ERROR        */
  interfaz_med_resultado_t resultado;
  interfaz_med_error_t     error;
} buzon_med_t;

static ActiveObject_t           *s_ao;
static const interfaz_med_ops_t *s_med_ops;
static const interfaz_gen_ops_t *s_gen_ops;
static uint32_t                  s_descartadas;

static buzon_med_t s_med;
static bool        s_med_evento;           /* EV_MED_DATOS en la cola      */

static bool     s_temp_hay, s_temp_evento;
static float    s_temp_c;
static uint32_t s_temp_t;

static bool     s_bat_hay, s_bat_evento, s_bat_cargando;
static uint8_t  s_bat_nivel;

static interfaz_gen_config_t s_gen_cfg;
static bool     s_gen_encendido, s_gen_evento;

/* ------------------------------------------------------------------ */
/* Seccion critica (PRIMASK guardado y restaurado: se puede anidar y    */
/* llamar desde una ISR)                                                */
/* ------------------------------------------------------------------ */
static uint32_t entrar(void)
{
  const uint32_t primask = __get_PRIMASK();
  __disable_irq();
  return primask;
}

static void salir(uint32_t primask)
{
  __set_PRIMASK(primask);
}

/* Lugares libres en la cola (dentro de la seccion critica) */
static uint32_t libres(void)
{
  const EventQueue_t *q = &s_ao->m_eventQueue;
  return q->m_arraySize - q->m_size;
}

/* Encola un evento de datos (dentro de la seccion critica). Con la
 * reserva siempre hay lugar; si igual no lo hubiera, el dato queda en el
 * buzon y el proximo setter de ese tipo reintenta. */
static bool publicar_dato(Event_t e)
{
  if ((NULL == s_ao) || (0u == libres()))
    return false;
  ActiveObject_send_event(s_ao, e);
  return true;
}

void interfaz_conectar(ActiveObject_t *ao, const interfaz_gen_config_t *gen_inicial)
{
  const uint32_t p = entrar();
  s_ao = ao;
  s_descartadas = 0u;
  memset(&s_med, 0, sizeof s_med);
  s_med_evento = false;
  s_temp_hay = s_temp_evento = false;
  s_temp_c = 0.0f;
  s_temp_t = 0u;
  s_bat_hay = s_bat_evento = s_bat_cargando = false;
  s_bat_nivel = 0u;
  if (NULL != gen_inicial)
    s_gen_cfg = *gen_inicial;
  s_gen_encendido = false;
  s_gen_evento = false;
  salir(p);
}

void interfaz_evento_sacado(Event_t e)
{
  const uint32_t p = entrar();
  switch (e) {
    case EV_MED_DATOS:   s_med_evento = false;  break;
    case EV_TEMPERATURA: s_temp_evento = false; break;
    case EV_BATERIA:     s_bat_evento = false;  break;
    case EV_GEN_ESTADO:  s_gen_evento = false;  break;
    default:                                    break;
  }
  salir(p);
}

uint32_t interfaz_entradas_descartadas(void)
{
  return s_descartadas;
}

/* ------------------------------------------------------------------ */
/* Entradas                                                            */
/* ------------------------------------------------------------------ */
bool interfaz_entrada(interfaz_entrada_t e)
{
  Event_t ev;
  switch (e) {
    case INTERFAZ_GIRO_HORARIO:     ev = EV_GIRO_HORARIO;     break;
    case INTERFAZ_GIRO_ANTIHORARIO: ev = EV_GIRO_ANTIHORARIO; break;
    case INTERFAZ_PULSAR:           ev = EV_PULSAR;           break;
    default:                        return false;
  }
  bool ok = false;
  const uint32_t p = entrar();
  if (NULL != s_ao) {
    if (libres() > UI_COLA_RESERVA) {
      ActiveObject_send_event(s_ao, ev);
      ok = true;
    } else {
      ++s_descartadas;
    }
  }
  salir(p);
  return ok;
}

/* ------------------------------------------------------------------ */
/* Medicion                                                            */
/* ------------------------------------------------------------------ */
void interfaz_registrar_medicion(const interfaz_med_ops_t *ops)
{
  const uint32_t p = entrar();
  s_med_ops = ops;
  salir(p);
}

const interfaz_med_ops_t *interfaz_med_ops(void)
{
  return s_med_ops;
}

void interfaz_med_en_curso(bool en_curso)
{
  const uint32_t p = entrar();
  memset(&s_med, 0, sizeof s_med);
  s_med.en_curso = en_curso;
  salir(p);
}

/* Avisa a la interfaz si no hay ya un evento de la medicion en la cola */
static void avisar_med(void)
{
  if (!s_med_evento)
    s_med_evento = publicar_dato(EV_MED_DATOS);
}

/* Acepta datos: hay una medicion en curso y todavia no termino */
static bool med_abierta(void)
{
  return (NULL != s_ao) && s_med.en_curso && (INTERFAZ_MED_NADA == s_med.fin);
}

bool interfaz_med_progreso(uint8_t porciento)
{
  bool ok = false;
  const uint32_t p = entrar();
  if (med_abierta()) {
    s_med.progreso = (porciento > 100u) ? 100u : porciento;
    s_med.hay_progreso = true;
    avisar_med();
    ok = true;
  }
  salir(p);
  return ok;
}

bool interfaz_med_resultado(const interfaz_med_resultado_t *r)
{
  bool ok = false;
  if (NULL == r)
    return false;
  const uint32_t p = entrar();
  if (med_abierta()) {
    s_med.resultado = *r;
    s_med.fin = INTERFAZ_MED_RESULTADO;
    avisar_med();
    ok = true;
  }
  salir(p);
  return ok;
}

bool interfaz_med_error(interfaz_med_error_t e)
{
  bool ok = false;
  if ((INTERFAZ_MED_FUERA_DE_RANGO != e) && (INTERFAZ_MED_SIN_INDUCTOR != e))
    return false;
  const uint32_t p = entrar();
  if (med_abierta()) {
    s_med.error = e;
    s_med.fin = INTERFAZ_MED_ERROR;
    avisar_med();
    ok = true;
  }
  salir(p);
  return ok;
}

bool interfaz_med_tomar(interfaz_med_lectura_t *l)
{
  if (NULL == l)
    return false;
  memset(l, 0, sizeof *l);
  const uint32_t p = entrar();
  if (INTERFAZ_MED_RESULTADO == s_med.fin) {
    l->tipo = INTERFAZ_MED_RESULTADO;
    l->resultado = s_med.resultado;
  } else if (INTERFAZ_MED_ERROR == s_med.fin) {
    l->tipo = INTERFAZ_MED_ERROR;
    l->error = s_med.error;
  } else if (s_med.hay_progreso) {
    l->tipo = INTERFAZ_MED_PROGRESO;
    l->progreso = s_med.progreso;
  }
  s_med.hay_progreso = false;
  salir(p);
  return INTERFAZ_MED_NADA != l->tipo;
}

/* ------------------------------------------------------------------ */
/* Encabezado                                                          */
/* ------------------------------------------------------------------ */
bool interfaz_temperatura(float celsius)
{
  if (!isfinite(celsius) || (celsius < TEMP_MIN_C) || (celsius > TEMP_MAX_C))
    return false;
  bool ok = false;
  const uint32_t p = entrar();
  if (NULL != s_ao) {
    s_temp_c = celsius;
    s_temp_t = HAL_GetTick();
    s_temp_hay = true;
    if (!s_temp_evento)
      s_temp_evento = publicar_dato(EV_TEMPERATURA);
    ok = true;
  }
  salir(p);
  return ok;
}

bool interfaz_temp_tomar(float *celsius, uint32_t *t_ms)
{
  const uint32_t p = entrar();
  const bool hay = s_temp_hay;
  if (NULL != celsius)
    *celsius = s_temp_c;
  if (NULL != t_ms)
    *t_ms = s_temp_t;
  salir(p);
  return hay;
}

bool interfaz_bateria(uint8_t nivel, bool cargando)
{
  if (nivel > 4u)
    return false;
  bool ok = false;
  const uint32_t p = entrar();
  if (NULL != s_ao) {
    s_bat_nivel = nivel;
    s_bat_cargando = cargando;
    s_bat_hay = true;
    if (!s_bat_evento)
      s_bat_evento = publicar_dato(EV_BATERIA);
    ok = true;
  }
  salir(p);
  return ok;
}

bool interfaz_bat_tomar(uint8_t *nivel, bool *cargando)
{
  const uint32_t p = entrar();
  const bool hay = s_bat_hay;
  if (NULL != nivel)
    *nivel = s_bat_nivel;
  if (NULL != cargando)
    *cargando = s_bat_cargando;
  salir(p);
  return hay;
}

/* ------------------------------------------------------------------ */
/* Generador                                                           */
/* ------------------------------------------------------------------ */
void interfaz_registrar_generador(const interfaz_gen_ops_t *ops)
{
  const uint32_t p = entrar();
  s_gen_ops = ops;
  salir(p);
}

const interfaz_gen_ops_t *interfaz_gen_ops(void)
{
  return s_gen_ops;
}

void interfaz_gen_estado(bool encendido)
{
  const uint32_t p = entrar();
  if (NULL != s_ao) {
    s_gen_encendido = encendido;
    if (!s_gen_evento)
      s_gen_evento = publicar_dato(EV_GEN_ESTADO);
  }
  salir(p);
}

void interfaz_gen_vigente(const interfaz_gen_config_t *cfg, bool encendido)
{
  const uint32_t p = entrar();
  if (NULL != cfg)
    s_gen_cfg = *cfg;
  s_gen_encendido = encendido;
  salir(p);
}

void interfaz_gen_config(interfaz_gen_config_t *cfg)
{
  if (NULL == cfg)
    return;
  const uint32_t p = entrar();
  *cfg = s_gen_cfg;
  salir(p);
}

bool interfaz_gen_encendido(void)
{
  const uint32_t p = entrar();
  const bool e = s_gen_encendido;
  salir(p);
  return e;
}
