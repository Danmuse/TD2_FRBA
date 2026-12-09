/*
 * ui_maquina.c
 *
 * Objeto activo de la interfaz (ver ui_maquina.h).
 */

#include "ui_maquina.h"

#include <string.h>

#include "main.h"             /* HAL_GetTick */
#include "activeobject.h"
#include "timeevent.h"
#include "srv_bateria.h"
#include "srv_generador.h"
#include "srv_medicion.h"
#include "tft_ayuda.h"
#include "tft_colores.h"
#include "tft_encabezado.h"
#include "tft_pant_generador.h"
#include "tft_pant_medicion.h"
#include "tft_pantallas.h"
#include "ui_bateria.h"
#include "ui_config.h"
#include "ui_entrada.h"
#include "ui_eventos.h"
#include "ui_valores.h"

/* Que se va a hacer al soltar, segun cuanto lleva apretado */
typedef enum {
  FASE_SUELTO = 0,
  FASE_CORTA,
  FASE_LARGA,
  FASE_MUY_LARGA
} fase_t;

typedef struct {
  ActiveObject_t super;            /* primero: el framework castea me     */
  ili9341_t     *lcd;
  ui_pantalla_t  pantalla;
  bool           valida;           /* la pulsacion empezo en esta pantalla */
  fase_t         fase;
  uint8_t        seleccion;        /* menu                                 */
  tft_seccion_t  seccion;          /* ilustracion -> seccion               */
  tft_gen_vista_t gen;
  ui_bateria_t   bat;
  const char    *ayuda;            /* ultimo texto de la ayuda             */
} ui_t;

static ui_t        s_ui;
static Event_t     s_cola[UI_COLA_EVENTOS];
static TimeEvent_t s_te_refresco;
static TimeEvent_t s_te_timeout;
static TimeEvent_t s_te_parpadeo;
static TimeEvent_t s_te_mensaje;
static uint32_t    s_ms;           /* ultimo ms procesado                  */
static uint32_t    s_perdidos;     /* eventos descartados (cola llena)     */

static StateResult_t st_inicial(void * const me, Event_t const e);
static StateResult_t st_splash(void * const me, Event_t const e);
static StateResult_t st_menu(void * const me, Event_t const e);
static StateResult_t st_ilustracion(void * const me, Event_t const e);
static StateResult_t st_inductancia(void * const me, Event_t const e);
static StateResult_t st_calidad(void * const me, Event_t const e);
static StateResult_t st_generador(void * const me, Event_t const e);

/* ------------------------------------------------------------------ */
/* Ayudantes                                                           */
/* ------------------------------------------------------------------ */

/* Arma un TimeEvent (siempre se borra antes: agregar uno armado dispara
 * assert_param, que en este proyecto cuelga el equipo) */
static void timer(TimeEvent_t *te, uint32_t ms, uint32_t periodo)
{
  (void)TimeEvent_delete(te);
  TimeEvent_add(te, &s_ui.super, ms, periodo);
}

static void timer_parar(TimeEvent_t *te)
{
  (void)TimeEvent_delete(te);
}

/* Encola un evento; con la cola llena lo descarta y lo cuenta (encolar con
 * la cola llena dispararia assert_param) */
static void publicar(Event_t e)
{
  if (EventQueue_is_full(&s_ui.super.m_eventQueue)) {
    ++s_perdidos;
    return;
  }
  ActiveObject_send_event(&s_ui.super, e);
}

static void despachar(void)
{
  Event_t e;
  while (SIG_NONE != (e = ActiveObject_get_event(&s_ui.super)))
    ActiveObject_dispatch(&s_ui.super, e);
}

static bool tiene_ayuda(const ui_t *me)
{
  return (UI_PANT_SPLASH != me->pantalla) && (UI_PANT_ILUSTRACION != me->pantalla);
}

/* Texto y color de la ayuda para la pantalla y la fase actuales */
static const char *texto_ayuda(const ui_t *me, uint16_t *color)
{
  const tft_gen_vista_t *g = &me->gen;
  *color = (FASE_SUELTO == me->fase) ? TFT_COLOR_ROTULO
         : ((FASE_CORTA == me->fase) ? TFT_COLOR_BLANCO : TFT_COLOR_AVISO);

  switch (me->pantalla) {
    case UI_PANT_MENU:
      if (FASE_SUELTO == me->fase) return "SHORT: NEXT   LONG: ENTER";
      if (FASE_CORTA == me->fase)  return "RELEASE: NEXT OPTION";
      return "RELEASE TO ENTER";

    case UI_PANT_INDUCTANCIA:
    case UI_PANT_CALIDAD:
      if (FASE_SUELTO == me->fase) return "SHORT: MEASURE  LONG: MENU";
      if (FASE_CORTA == me->fase)  return "RELEASE TO MEASURE AGAIN";
      return "RELEASE TO GO TO MENU";

    case UI_PANT_GENERADOR:
      if (g->editando) {
        if (FASE_SUELTO == me->fase) return "SHORT: +1 STEP  LONG: CONFIRM";
        if (FASE_CORTA == me->fase)  return "RELEASE: +1 STEP";
        return "RELEASE TO CONFIRM";
      }
      if (TFT_GEN_FRANJA == g->foco) {
        if (FASE_SUELTO == me->fase)
          return g->encendido ? "SHORT: NEXT  LONG: OFF" : "SHORT: NEXT  LONG: ON  5s: MENU";
        if (FASE_CORTA == me->fase)
          return "RELEASE: NEXT FIELD";
        if (FASE_LARGA == me->fase)
          return g->encendido ? "RELEASE TO TURN OFF" : "RELEASE TO TURN ON";
        *color = TFT_COLOR_ALARMA;   /* muy larga con accion propia */
        return g->encendido ? "TURN OFF FIRST" : "RELEASE TO EXIT";
      }
      if (FASE_SUELTO == me->fase) return "SHORT: NEXT  LONG: EDIT";
      if (FASE_CORTA == me->fase)  return "RELEASE: NEXT FIELD";
      return "RELEASE TO EDIT";

    default:
      return "";
  }
}

static void ayuda_actualizar(ui_t *me)
{
  uint16_t color;
  if (!tiene_ayuda(me))
    return;
  me->ayuda = texto_ayuda(me, &color);
  tft_ayuda_texto(me->lcd, me->ayuda, color);
}

static void ayuda_dibujar(ui_t *me)
{
  uint16_t color;
  me->ayuda = texto_ayuda(me, &color);
  tft_ayuda_dibujar(me->lcd, me->ayuda, color);
}

/* Al entrar a una pantalla: ninguna pulsacion en curso le pertenece */
static void entrar(ui_t *me, ui_pantalla_t p)
{
  me->pantalla = p;
  me->valida = false;
  me->fase = FASE_SUELTO;
  me->ayuda = "";
}

/* Fin de una pulsacion; si la pantalla sigue, la ayuda vuelve al reposo */
static void fin_pulsacion(ui_t *me, bool redibujar)
{
  me->valida = false;
  me->fase = FASE_SUELTO;
  if (redibujar && tiene_ayuda(me)) {
    ayuda_actualizar(me);
    tft_ayuda_tiempo(me->lcd, 0u);
  }
}

/* Eventos comunes de las pantallas con franja: bateria, y en las que
 * tienen ayuda, el pulsador apretado y el indicador de tiempo. Devuelve
 * true si el evento quedo manejado. */
static bool comun(ui_t *me, Event_t e)
{
  const uint32_t ahora = HAL_GetTick();
  switch (e) {
    case EV_REFRESCO: {
      srv_bat_lectura_t l;
      srv_bat_leer(&l);
      if (ui_bateria_actualizar(&me->bat, l.nivel, l.cargando, ahora))
        tft_enc_bateria(me->lcd, me->bat.mostrado, me->bat.cargando);
      if (tiene_ayuda(me))
        tft_ayuda_tiempo(me->lcd, me->valida ? ui_entrada_ms_apretado(ahora) : 0u);
      return true;
    }

    case EV_PULSADOR_ABAJO:
      if (tiene_ayuda(me)) {
        me->valida = true;
        me->fase = FASE_CORTA;
        ayuda_actualizar(me);
      }
      return true;

    case EV_UMBRAL_LARGO:
    case EV_UMBRAL_MUY_LARGO:
      if (me->valida) {
        me->fase = (EV_UMBRAL_LARGO == e) ? FASE_LARGA : FASE_MUY_LARGA;
        ayuda_actualizar(me);
        tft_ayuda_tiempo(me->lcd, ui_entrada_ms_apretado(ahora));
      }
      return true;

    case EV_GIRO_HORARIO:       /* reservados: el encoder todavia no los genera */
    case EV_GIRO_ANTIHORARIO:
      return true;

    default:
      return false;
  }
}

static StateResult_t resultado_comun(ui_t *me, Event_t e)
{
  return comun(me, e) ? STATEMACHINE_HANDLED() : STATEMACHINE_IGNORED();
}

/* ------------------------------------------------------------------ */
/* Estados                                                             */
/* ------------------------------------------------------------------ */

static StateResult_t st_inicial(void * const me, Event_t const e)
{
  (void)e;
  return STATEMACHINE_TRANSITION(me, st_splash);
}

static StateResult_t st_splash(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  switch (e) {
    case SIG_ENTRY:
      entrar(me, UI_PANT_SPLASH);
      tft_pant_splash(me->lcd);
      timer(&s_te_timeout, UI_SPLASH_MS, 0u);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      timer_parar(&s_te_timeout);
      return STATEMACHINE_HANDLED();
    case EV_TIMEOUT:
      return STATEMACHINE_TRANSITION(me, st_menu);
    default:
      return STATEMACHINE_IGNORED();   /* sin franja ni ayuda: el pulsador no cuenta */
  }
}

static StateResult_t st_menu(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  switch (e) {
    case SIG_ENTRY:
      entrar(me, UI_PANT_MENU);
      tft_enc_dibujar(me->lcd, NULL, 0u, me->bat.mostrado, me->bat.cargando);
      tft_pant_menu(me->lcd, me->seleccion);
      ayuda_dibujar(me);
      return STATEMACHINE_HANDLED();

    case EV_PULSACION_CORTA:
      if (!me->valida)
        return STATEMACHINE_HANDLED();
      me->seleccion = (uint8_t)((me->seleccion + 1u) % TFT_SECCIONES);
      tft_pant_menu_seleccion(me->lcd, me->seleccion);
      fin_pulsacion(me, true);
      return STATEMACHINE_HANDLED();

    case EV_PULSACION_LARGA:
    case EV_PULSACION_MUY_LARGA:
      if (!me->valida)
        return STATEMACHINE_HANDLED();
      me->seccion = (tft_seccion_t)me->seleccion;
      fin_pulsacion(me, false);
      return STATEMACHINE_TRANSITION(me, st_ilustracion);

    default:
      return resultado_comun(me, e);
  }
}

static StateResult_t st_ilustracion(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  switch (e) {
    case SIG_ENTRY:
      entrar(me, UI_PANT_ILUSTRACION);
      tft_enc_dibujar(me->lcd, NULL, 0u, me->bat.mostrado, me->bat.cargando);
      tft_pant_ilustracion(me->lcd, me->seccion);
      timer(&s_te_timeout, UI_ILUSTRACION_MS, 0u);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      timer_parar(&s_te_timeout);
      return STATEMACHINE_HANDLED();
    case EV_TIMEOUT:
      if (TFT_SECCION_GENERADOR == me->seccion)
        return STATEMACHINE_TRANSITION(me, st_generador);
      if (TFT_SECCION_CALIDAD == me->seccion)
        return STATEMACHINE_TRANSITION(me, st_calidad);
      return STATEMACHINE_TRANSITION(me, st_inductancia);
    case EV_REFRESCO:
      return resultado_comun(me, e);   /* bateria (sin ayuda) */
    default:
      return STATEMACHINE_IGNORED();   /* el pulsador no cuenta */
  }
}

/* Inductometro y Q-metro */
static StateResult_t medicion(ui_t *me, Event_t e, ui_pantalla_t p)
{
  switch (e) {
    case SIG_ENTRY:
      entrar(me, p);
      tft_enc_dibujar(me->lcd, NULL, 0u, me->bat.mostrado, me->bat.cargando);
      tft_pant_med_dibujar(me->lcd, (UI_PANT_CALIDAD == p) ? TFT_MED_CALIDAD : TFT_MED_INDUCTANCIA);
      ayuda_dibujar(me);
      srv_med_iniciar();
      return STATEMACHINE_HANDLED();

    case SIG_EXIT:
      srv_med_detener();
      return STATEMACHINE_HANDLED();

    case EV_REFRESCO: {
      uint8_t progreso = 0u;
      srv_med_resultado_t r;
      srv_med_estado_t est = srv_med_estado(&progreso);
      bool hay = srv_med_resultado(&r);
      (void)comun(me, e);
      tft_pant_med_actualizar(me->lcd, est, progreso, hay ? &r : NULL);
      return STATEMACHINE_HANDLED();
    }

    case EV_PULSACION_CORTA:
      if (!me->valida)
        return STATEMACHINE_HANDLED();
      srv_med_iniciar();
      tft_pant_med_actualizar(me->lcd, SRV_MED_BARRIENDO, 0u, NULL);
      fin_pulsacion(me, true);
      return STATEMACHINE_HANDLED();

    case EV_PULSACION_LARGA:
    case EV_PULSACION_MUY_LARGA:
      if (!me->valida)
        return STATEMACHINE_HANDLED();
      fin_pulsacion(me, false);
      return STATEMACHINE_TRANSITION(me, st_menu);

    default:
      return resultado_comun(me, e);
  }
}

static StateResult_t st_inductancia(void * const me, Event_t const e)
{
  return medicion((ui_t *)me, e, UI_PANT_INDUCTANCIA);
}

static StateResult_t st_calidad(void * const me, Event_t const e)
{
  return medicion((ui_t *)me, e, UI_PANT_CALIDAD);
}

/* Un paso del valor en edicion */
static void avanzar(ui_t *me)
{
  srv_gen_config_t *c = &me->gen.cfg;
  switch (me->gen.foco) {
    case TFT_GEN_AMPLITUD:      c->amplitud_mvpp = ui_val_amplitud_siguiente(c->amplitud_mvpp); break;
    case TFT_GEN_OFFSET:        c->offset_mv = ui_val_offset_siguiente(c->offset_mv); break;
    case TFT_GEN_FORMA:         c->forma = ui_val_forma_siguiente(c->forma); break;
    case TFT_GEN_MULTIPLICADOR: c->exponente = ui_val_exponente_siguiente(c->exponente); break;
    case TFT_GEN_FRECUENCIA:
      c->frecuencia_hz = ui_val_frecuencia_siguiente(c->frecuencia_hz, c->exponente);
      break;
    default:
      break;
  }
}

/* Pulsacion larga en el generador (y muy larga sin accion propia) */
static void gen_larga(ui_t *me)
{
  tft_gen_vista_t *g = &me->gen;
  if (g->editando) {                       /* confirmar */
    g->editando = false;
    g->visible = true;
    timer_parar(&s_te_parpadeo);
  } else if (TFT_GEN_FRANJA == g->foco) {  /* encender / apagar */
    if (g->encendido)
      srv_gen_apagar();
    else
      srv_gen_encender();
    g->encendido = srv_gen_encendido();
    g->aviso = false;
    timer_parar(&s_te_mensaje);
  } else {                                 /* editar */
    g->editando = true;
    g->visible = true;
    timer(&s_te_parpadeo, UI_PARPADEO_VISIBLE_MS, 0u);
  }
}

static StateResult_t st_generador(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  tft_gen_vista_t *g = &me->gen;
  switch (e) {
    case SIG_ENTRY:
      entrar(me, UI_PANT_GENERADOR);
      if (srv_gen_encendido())     /* se entra con el generador apagado */
        srv_gen_apagar();
      g->encendido = false;
      g->foco = TFT_GEN_FRANJA;
      g->editando = false;
      g->visible = true;
      g->aviso = false;
      srv_gen_aplicar(&g->cfg);
      tft_pant_gen_dibujar(me->lcd, g, me->bat.mostrado, me->bat.cargando);
      ayuda_dibujar(me);
      return STATEMACHINE_HANDLED();

    case SIG_EXIT:
      timer_parar(&s_te_parpadeo);
      timer_parar(&s_te_mensaje);
      g->editando = false;
      g->aviso = false;
      return STATEMACHINE_HANDLED();

    case EV_PULSACION_CORTA:
      if (!me->valida)
        return STATEMACHINE_HANDLED();
      if (g->editando) {
        avanzar(me);
        srv_gen_aplicar(&g->cfg);          /* en vivo, aunque este encendido */
        g->visible = true;
        timer(&s_te_parpadeo, UI_PARPADEO_VISIBLE_MS, 0u);
      } else {
        g->foco = (uint8_t)((g->foco + 1u) % TFT_GEN_ELEMENTOS);
      }
      tft_pant_gen_actualizar(me->lcd, g);
      fin_pulsacion(me, true);
      return STATEMACHINE_HANDLED();

    case EV_PULSACION_LARGA:
      if (!me->valida)
        return STATEMACHINE_HANDLED();
      gen_larga(me);
      tft_pant_gen_actualizar(me->lcd, g);
      fin_pulsacion(me, true);
      return STATEMACHINE_HANDLED();

    case EV_PULSACION_MUY_LARGA:
      if (!me->valida)
        return STATEMACHINE_HANDLED();
      if (!g->editando && (TFT_GEN_FRANJA == g->foco)) {
        if (!g->encendido) {
          fin_pulsacion(me, false);
          return STATEMACHINE_TRANSITION(me, st_menu);
        }
        g->aviso = true;                   /* no sale: hay que apagarlo antes */
        timer(&s_te_mensaje, UI_MENSAJE_MS, 0u);
      } else {
        gen_larga(me);
      }
      tft_pant_gen_actualizar(me->lcd, g);
      fin_pulsacion(me, true);
      return STATEMACHINE_HANDLED();

    case EV_PARPADEO:
      if (g->editando) {
        g->visible = !g->visible;
        timer(&s_te_parpadeo, g->visible ? UI_PARPADEO_VISIBLE_MS : UI_PARPADEO_OCULTO_MS, 0u);
        tft_pant_gen_actualizar(me->lcd, g);
      }
      return STATEMACHINE_HANDLED();

    case EV_FIN_MENSAJE:
      if (g->aviso) {
        g->aviso = false;
        tft_pant_gen_actualizar(me->lcd, g);
      }
      return STATEMACHINE_HANDLED();

    default:
      return resultado_comun(me, e);
  }
}

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */

void ui_maquina_iniciar(ili9341_t *lcd)
{
  const uint32_t ahora = HAL_GetTick();

  memset(&s_ui, 0, sizeof s_ui);
  s_ui.lcd = lcd;
  s_ui.ayuda = "";
  ui_val_config_inicial(&s_ui.gen.cfg);
  ui_bateria_iniciar(&s_ui.bat);
  srv_bat_iniciar();
  srv_bat_lectura_t bat;
  srv_bat_leer(&bat);   /* registra la lectura del arranque */
  (void)ui_bateria_actualizar(&s_ui.bat, bat.nivel, bat.cargando, ahora);
  srv_gen_iniciar();
  ui_entrada_iniciar(ahora);
  s_perdidos = 0u;

  /* si se vuelve a iniciar (tests), primero se sacan de la lista: el
   * constructor solo pone los punteros en NULL */
  (void)TimeEvent_delete(&s_te_refresco);
  (void)TimeEvent_delete(&s_te_timeout);
  (void)TimeEvent_delete(&s_te_parpadeo);
  (void)TimeEvent_delete(&s_te_mensaje);
  TimeEvent_constructor(&s_te_refresco, EV_REFRESCO);
  TimeEvent_constructor(&s_te_timeout, EV_TIMEOUT);
  TimeEvent_constructor(&s_te_parpadeo, EV_PARPADEO);
  TimeEvent_constructor(&s_te_mensaje, EV_FIN_MENSAJE);

  ActiveObject_constructor(&s_ui.super, st_inicial);
  ActiveObject_start(&s_ui.super, s_cola, UI_COLA_EVENTOS);   /* ENTRY del splash */
  timer(&s_te_refresco, UI_REFRESCO_MS, UI_REFRESCO_MS);
  s_ms = HAL_GetTick();
}

void ui_maquina_tick(void)
{
  const uint32_t ahora = HAL_GetTick();

  /* un TimeEvent_run_iteration por ms; si el bucle se demoro, se
   * recuperan todos. Se despacha despues de cada ms: la cola nunca junta
   * mas que lo de un ms (4 TimeEvent como mucho). */
  while (s_ms != ahora) {
    ++s_ms;
    TimeEvent_run_iteration();
    despachar();
  }

  uint8_t m = ui_entrada_muestrear(ahora);
  if (m & UI_PULS_APRETADO)          publicar(EV_PULSADOR_ABAJO);
  if (m & UI_PULS_UMBRAL_LARGO)      publicar(EV_UMBRAL_LARGO);
  if (m & UI_PULS_UMBRAL_MUY_LARGO)  publicar(EV_UMBRAL_MUY_LARGO);
  if (m & UI_PULS_CORTA)             publicar(EV_PULSACION_CORTA);
  if (m & UI_PULS_LARGA)             publicar(EV_PULSACION_LARGA);
  if (m & UI_PULS_MUY_LARGA)         publicar(EV_PULSACION_MUY_LARGA);
  despachar();
}

void ui_maquina_info(ui_maquina_info_t *info)
{
  if (NULL == info)
    return;
  info->pantalla     = s_ui.pantalla;
  info->seleccion    = s_ui.seleccion;
  info->seccion      = (uint8_t)s_ui.seccion;
  info->gen          = s_ui.gen;
  info->bat_nivel    = s_ui.bat.mostrado;
  info->bat_cargando = s_ui.bat.cargando;
  info->ayuda        = s_ui.ayuda;
  info->perdidos     = s_perdidos;
}
