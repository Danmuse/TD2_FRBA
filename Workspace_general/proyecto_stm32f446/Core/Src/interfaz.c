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
#include "registro.h"
#include "ui_config.h"     /* UI_COLA_RESERVA */
#include "ui_eventos.h"
#include "ui_formato.h"    /* ui_fmt_ajuste */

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

/* Tabla de ajustes (USER SETTINGS): para agregar uno, una entrada en
 * interfaz_ajuste_t (interfaz.h) y su fila aca. HOY NINGUNO ACTUA: ver
 * interfaz.h. */
#define AJ_BRILLO_INICIAL  100
#define AJ_BUZZER_INICIAL  1
static const char *const k_apagado_encendido[2] = { "OFF", "ON" };
static const interfaz_ajuste_def_t k_ajustes[INTERFAZ_AJUSTES] = {
  [INTERFAZ_AJUSTE_BRILLO] = { "BRIGHTNESS", "%", 0, 100, 10, AJ_BRILLO_INICIAL, NULL },
  [INTERFAZ_AJUSTE_BUZZER] = { "BUZZER", "", 0, 1, 1, AJ_BUZZER_INICIAL, k_apagado_encendido },
};

static interfaz_ajuste_aplicar_t s_aj_fn[INTERFAZ_AJUSTES];
static int32_t  s_aj_valor[INTERFAZ_AJUSTES] = {     /* vigentes          */
  [INTERFAZ_AJUSTE_BRILLO] = AJ_BRILLO_INICIAL,
  [INTERFAZ_AJUSTE_BUZZER] = AJ_BUZZER_INICIAL,
};
static int32_t  s_aj_pendiente[INTERFAZ_AJUSTES];   /* de ajuste_poner   */
static uint32_t s_aj_marcas;                        /* bit id: pendiente */
static bool     s_aj_evento;
_Static_assert(INTERFAZ_AJUSTES <= 32, "s_aj_marcas tiene un bit por ajuste");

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
  for (uint32_t i = 0u; i < (uint32_t)INTERFAZ_AJUSTES; ++i)
    s_aj_valor[i] = k_ajustes[i].inicial;
  s_aj_marcas = 0u;
  s_aj_evento = false;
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
    case EV_AJUSTE:      s_aj_evento = false;   break;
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

/* ------------------------------------------------------------------ */
/* Ajustes                                                             */
/* ------------------------------------------------------------------ */
const interfaz_ajuste_def_t *interfaz_ajuste_definicion(interfaz_ajuste_t id)
{
  return ((unsigned)id < (unsigned)INTERFAZ_AJUSTES) ? &k_ajustes[id] : NULL;
}

/* v esta en el rango y en el paso del ajuste */
static bool aj_valido(const interfaz_ajuste_def_t *d, int32_t v)
{
  return (d->paso > 0) && (v >= d->minimo) && (v <= d->maximo) && (0 == (v - d->minimo) % d->paso);
}

bool interfaz_aj_aplicar(interfaz_ajuste_t id, int32_t v)
{
  const interfaz_ajuste_def_t *d = interfaz_ajuste_definicion(id);
  if (NULL == d)
    return false;
  uint32_t p = entrar();
  const interfaz_ajuste_aplicar_t f = s_aj_fn[id];
  salir(p);
  if ((NULL != f) && aj_valido(d, v) && f(v)) {
    p = entrar();
    s_aj_valor[id] = v;
    salir(p);
    return true;
  }
  char txt[UI_FMT_MAX_AJUSTE + 8u];
  ui_fmt_ajuste(txt, sizeof txt, d, v);
  registro("UI: no se pudo aplicar %s = %s%s\r\n", d->nombre, txt,
           (NULL == f) ? " (no hay modulo registrado)" : "");
  return false;
}

bool interfaz_registrar_ajuste(interfaz_ajuste_t id, interfaz_ajuste_aplicar_t aplicar)
{
  if (NULL == interfaz_ajuste_definicion(id))
    return false;
  const uint32_t p = entrar();
  s_aj_fn[id] = aplicar;
  const int32_t v = s_aj_valor[id];
  salir(p);
  if (NULL != aplicar)
    (void)interfaz_aj_aplicar(id, v);   /* el modulo arranca igual que la pantalla */
  return true;
}

bool interfaz_ajuste_poner(interfaz_ajuste_t id, int32_t valor)
{
  const interfaz_ajuste_def_t *d = interfaz_ajuste_definicion(id);
  if ((NULL == d) || !aj_valido(d, valor))
    return false;
  bool ok = false;
  const uint32_t p = entrar();
  if (NULL != s_ao) {
    s_aj_pendiente[id] = valor;
    s_aj_marcas |= 1u << (uint32_t)id;
    if (!s_aj_evento)
      s_aj_evento = publicar_dato(EV_AJUSTE);
    ok = true;
  }
  salir(p);
  return ok;
}

bool interfaz_aj_tomar(interfaz_ajuste_t *id, int32_t *v)
{
  bool hay = false;
  const uint32_t p = entrar();
  for (uint32_t i = 0u; i < (uint32_t)INTERFAZ_AJUSTES; ++i) {
    if (0u != (s_aj_marcas & (1u << i))) {
      s_aj_marcas &= ~(1u << i);
      if (NULL != id)
        *id = (interfaz_ajuste_t)i;
      if (NULL != v)
        *v = s_aj_pendiente[i];
      hay = true;
      break;
    }
  }
  salir(p);
  return hay;
}

int32_t interfaz_ajuste_valor(interfaz_ajuste_t id)
{
  if (NULL == interfaz_ajuste_definicion(id))
    return 0;
  const uint32_t p = entrar();
  const int32_t v = s_aj_valor[id];
  salir(p);
  return v;
}
