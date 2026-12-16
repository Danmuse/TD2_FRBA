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
#include "interfaz_interno.h"
#include "registro.h"
#include "tft_colores.h"
#include "tft_encabezado.h"
#include "tft_pantallas.h"
#include "tft_rre_ext.h"
#include "ui_bateria.h"
#include "ui_config.h"
#include "ui_entrada.h"
#include "ui_eventos.h"
#include "ui_valores.h"

_Static_assert(UI_COLA_EVENTOS > UI_COLA_RESERVA + UI_ENTRADA_MAX,
               "la cola no tiene lugar para las entradas de un muestreo");

/* Opciones del menu: USER SETTINGS es la ultima y UI_MENU_AJUSTES en 0 la
 * saca */
_Static_assert(TFT_SECCION_AJUSTES == TFT_SECCIONES - 1, "USER SETTINGS tiene que ser la ultima opcion");
#if UI_MENU_AJUSTES
#define MENU_OPCIONES  ((uint8_t)TFT_SECCIONES)
#else
#define MENU_OPCIONES  ((uint8_t)TFT_SECCION_AJUSTES)
#endif

/* Contenido dibujado (para no redibujar la pantalla al pasar entre
 * estados de la misma seccion) */
typedef enum {
  PANT_NINGUNA = 0,
  PANT_SPLASH,
  PANT_MENU,
  PANT_ILUSTRACION,
  PANT_INDUCTANCIA,
  PANT_CALIDAD,
  PANT_GENERADOR,
  PANT_AJUSTES
} pantalla_t;

/* Textos de la franja: rojo con el foco en la franja, gris si solo
 * informa y amarillo mientras se mide */
typedef enum {
  FR_MEDIR = 0,
  FR_VOLVER,
  FR_MIDIENDO,
  FR_ENCENDER,
  FR_APAGAR,
  FR_ELEGIR,
  FR_CONFIRMAR,
  FR_CANTIDAD
} franja_t;

static const struct {
  const char *texto;
  uint16_t    color;
} k_franja[FR_CANTIDAD] = {
  [FR_MEDIR]     = { "PRESS TO MEASURE",  TFT_COLOR_FOCO },
  [FR_VOLVER]    = { "PRESS TO BACK",     TFT_COLOR_FOCO },
  [FR_MIDIENDO]  = { "MEASURING...",      TFT_COLOR_PROGRESO },
  [FR_ENCENDER]  = { "PRESS TO TURN ON",  TFT_COLOR_FOCO },
  [FR_APAGAR]    = { "PRESS TO TURN OFF", TFT_COLOR_FOCO },
  [FR_ELEGIR]    = { "PRESS TO SELECT",   TFT_COLOR_TEXTO },
  [FR_CONFIRMAR] = { "PRESS TO CONFIRM",  TFT_COLOR_TEXTO },
};

typedef struct {
  ActiveObject_t   super;          /* primero: el framework castea me (A)  */
  StateMachine_t   enc;            /* B: el encabezado                     */
  ili9341_t       *lcd;
  /* A */
  pantalla_t       pantalla;
  uint8_t          opcion;         /* menu                                 */
  tft_seccion_t    seccion;        /* elegida en el menu                   */
  tft_med_modo_t   med_modo;
  bool             med_volver;     /* foco en PRESS TO BACK                */
  tft_med_estado_t med_estado;
  uint8_t          med_progreso;
  tft_gen_vista_t  gen;
  tft_aj_vista_t   aj;
  const char      *franja;         /* NULL: el logo                        */
  uint16_t         franja_color;
  /* B */
  ui_bateria_t     bat;
  bool             bat_hay;
} ui_t;

static ui_t        s_ui;
static Event_t     s_cola[UI_COLA_EVENTOS];
static TimeEvent_t s_te_muestreo;
static TimeEvent_t s_te_timeout;
static TimeEvent_t s_te_parpadeo;
static TimeEvent_t s_te_ciclo;
static TimeEvent_t s_te_fin;
// static TimeEvent_t s_te_gradiente;

static StateResult_t st_inicial(void * const me, Event_t const e);
static StateResult_t st_splash(void * const me, Event_t const e);
static StateResult_t st_menu(void * const me, Event_t const e);
static StateResult_t st_ilustracion(void * const me, Event_t const e);
static StateResult_t st_med_espera(void * const me, Event_t const e);
static StateResult_t st_med_midiendo(void * const me, Event_t const e);
static StateResult_t st_gen_navegando(void * const me, Event_t const e);
static StateResult_t st_gen_editando(void * const me, Event_t const e);
static StateResult_t st_gen_encendido(void * const me, Event_t const e);
static StateResult_t st_aj_navegando(void * const me, Event_t const e);
static StateResult_t st_aj_editando(void * const me, Event_t const e);
static StateResult_t st_enc_inicial(void * const me, Event_t const e);
static StateResult_t st_enc_bateria(void * const me, Event_t const e);
static StateResult_t st_enc_temperatura(void * const me, Event_t const e);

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

/* ---- parpadeo del valor en edicion (generador y ajustes) ----
 * En edicion s_te_parpadeo esta siempre armado, salvo entre que vence y
 * se despacha su EV_PARPADEO. Un giro reinicia el parpadeo en la parte
 * visible; si justo vencio (TimeEvent_delete devuelve 0), su EV_PARPADEO
 * ya esta en la cola detras del giro y, de no descartarlo, apagaria el
 * valor recien cambiado. */
static bool s_parpadeo_descartar;

static void parpadeo_iniciar(bool *visible)
{
  *visible = true;
  s_parpadeo_descartar = false;
  timer(&s_te_parpadeo, UI_PARPADEO_VISIBLE_MS, 0u);
}

static void parpadeo_parar(bool *visible)
{
  *visible = true;
  s_parpadeo_descartar = false;
  timer_parar(&s_te_parpadeo);
}

/* giro: el valor nuevo se ve enseguida y la parte visible empieza de nuevo */
static void parpadeo_girar(bool *visible)
{
  *visible = true;
  if (0u == TimeEvent_delete(&s_te_parpadeo))
    s_parpadeo_descartar = true;
  TimeEvent_add(&s_te_parpadeo, &s_ui.super, UI_PARPADEO_VISIBLE_MS, 0u);
}

/* EV_PARPADEO: alterna y rearma; false si era el evento viejo de un giro */
static bool parpadeo_vencio(bool *visible)
{
  if (s_parpadeo_descartar) {
    s_parpadeo_descartar = false;
    return false;
  }
  *visible = !*visible;
  timer(&s_te_parpadeo, *visible ? UI_PARPADEO_VISIBLE_MS : UI_PARPADEO_OCULTO_MS, 0u);
  return true;
}

static const char *sin_modulo(bool hay_modulo)
{
  return hay_modulo ? "" : " (no hay modulo registrado)";
}

/*
static void poner_logo(ui_t *me)
{
  me->franja = NULL;
  drawGradientMenu(me->lcd, true, 0u, TFT_CONTENIDO_Y);
  tft_enc_logo(me->lcd);
}

static void poner_franja(ui_t *me, franja_t f)
{
  me->franja = k_franja[f].texto;
  me->franja_color = k_franja[f].color;

  // Limpia la franja de texto del header (y = 54..71) y dibuja el texto RRE centrado
  ili9341_fill_rect(me->lcd, DEFAULT_BACKGROUND_COLOR, 0, 52, SCR_WD, 20u);
  configFont(&g_font, &rreInstance_12x16, me->franja_color,
             1u, 1u, 1u, LETTER_SPACING_SIZE, 8u, DEFAULT_BACKGROUND_COLOR, true);
  rre_print_str(&g_font, ALIGN_CENTER, 54, me->franja);
}
*/

static void poner_logo(ui_t *me)
{
  me->franja = NULL;
  tft_enc_logo(me->lcd);
}

static void poner_franja(ui_t *me, franja_t f)
{
  me->franja = k_franja[f].texto;
  me->franja_color = k_franja[f].color;
  tft_enc_franja(me->lcd, me->franja, me->franja_color);
}

/* ---- medicion ---- */
static void med_mostrar(ui_t *me, tft_med_estado_t estado, uint8_t progreso,
                        const interfaz_med_resultado_t *r)
{
  me->med_estado = estado;
  me->med_progreso = progreso;
  tft_pant_med_actualizar(me->lcd, estado, progreso, r);
}

/* Marca la medicion en curso y llama a iniciar(). Devuelve si arranco. */
static bool med_iniciar(ui_t *me)
{
  const interfaz_med_ops_t *ops = interfaz_med_ops();
  const interfaz_med_modo_t m =
      (TFT_MED_CALIDAD == me->med_modo) ? INTERFAZ_MED_CALIDAD : INTERFAZ_MED_INDUCTANCIA;
  /* antes de iniciar: el modulo puede publicar desde adentro */
  interfaz_med_en_curso(true);
  if ((NULL != ops) && (NULL != ops->iniciar) && ops->iniciar(m))
    return true;
  interfaz_med_en_curso(false);
  registro("UI: no se pudo iniciar la medicion%s\r\n", sin_modulo(NULL != ops));
  return false;
}

/* ---- generador ---- */
static void gen_franja(ui_t *me)
{
  const tft_gen_vista_t *g = &me->gen;
  if (g->encendido)
    poner_franja(me, FR_APAGAR);
  else if (g->editando)
    poner_franja(me, FR_CONFIRMAR);
  else if (TFT_GEN_ENCENDER == g->foco)
    poner_franja(me, FR_ENCENDER);
  else if (TFT_GEN_VOLVER == g->foco)
    poner_franja(me, FR_VOLVER);
  else
    poner_franja(me, FR_ELEGIR);
}

/* Todo si se llega desde otra pantalla; si no, solo lo que cambio */
static void gen_mostrar(ui_t *me)
{
  if (PANT_GENERADOR != me->pantalla) {
    me->pantalla = PANT_GENERADOR;
    tft_pant_gen_dibujar(me->lcd, &me->gen);
  } else {
    tft_pant_gen_actualizar(me->lcd, &me->gen);
  }
  gen_franja(me);
}

static bool gen_encender(ui_t *me)
{
  const interfaz_gen_ops_t *ops = interfaz_gen_ops();
  if ((NULL != ops) && (NULL != ops->encender) && ops->encender(&me->gen.cfg)) {
    interfaz_gen_vigente(&me->gen.cfg, true);
    return true;
  }
  registro("UI: no se pudo encender el generador%s\r\n", sin_modulo(NULL != ops));
  return false;
}

static bool gen_apagar(void)
{
  const interfaz_gen_ops_t *ops = interfaz_gen_ops();
  if ((NULL != ops) && (NULL != ops->apagar) && ops->apagar()) {
    interfaz_gen_vigente(NULL, false);
    return true;
  }
  registro("UI: no se pudo apagar el generador%s\r\n", sin_modulo(NULL != ops));
  return false;
}

/* Confirma el valor en edicion; si no se puede, vuelve a la ultima
 * configuracion aplicada */
static void gen_aplicar(ui_t *me)
{
  const interfaz_gen_ops_t *ops = interfaz_gen_ops();
  if ((NULL != ops) && (NULL != ops->aplicar) && ops->aplicar(&me->gen.cfg)) {
    interfaz_gen_vigente(&me->gen.cfg, false);
    return;
  }
  registro("UI: no se pudo aplicar la configuracion del generador%s\r\n", sin_modulo(NULL != ops));
  interfaz_gen_config(&me->gen.cfg);
}

/* Un paso del valor en edicion: dir = +1 (horario) o -1 (antihorario) */
static void gen_paso(ui_t *me, int8_t dir)
{
  interfaz_gen_config_t *c = &me->gen.cfg;
  switch (me->gen.foco) {
    case TFT_GEN_AMPLITUD:      c->amplitud_mvpp = ui_val_amplitud(c->amplitud_mvpp, dir); break;
    case TFT_GEN_OFFSET:        c->offset_mv = ui_val_offset(c->offset_mv, dir); break;
    case TFT_GEN_FORMA:         c->forma = ui_val_forma(c->forma, dir); break;
    case TFT_GEN_MULTIPLICADOR: me->gen.exponente = ui_val_exponente(me->gen.exponente, dir); break;
    case TFT_GEN_FRECUENCIA:
      c->frecuencia_hz = ui_val_frecuencia(c->frecuencia_hz, me->gen.exponente, dir);
      break;
    default:
      break;
  }
}

/* ---- ajustes ---- */
/* Todo si se llega desde otra pantalla; si no, solo lo que cambio. Los
 * valores son siempre los vigentes (se aplican en vivo). */
static void aj_mostrar(ui_t *me)
{
  tft_aj_vista_t *a = &me->aj;
  for (uint8_t k = 0u; k < (uint8_t)INTERFAZ_AJUSTES; ++k)
    a->valor[k] = interfaz_ajuste_valor((interfaz_ajuste_t)k);
  if (PANT_AJUSTES != me->pantalla) {
    me->pantalla = PANT_AJUSTES;
    tft_pant_aj_dibujar(me->lcd, a);
  } else {
    tft_pant_aj_actualizar(me->lcd, a);
  }
  if (a->editando)
    poner_franja(me, FR_CONFIRMAR);
  else if (TFT_AJ_VOLVER == a->foco)
    poner_franja(me, FR_VOLVER);
  else
    poner_franja(me, FR_ELEGIR);
}

/* Aplica lo que pusieron los modulos con interfaz_ajuste_poner */
static void aj_pendientes(void)
{
  interfaz_ajuste_t id;
  int32_t v;
  while (interfaz_aj_tomar(&id, &v))
    (void)interfaz_aj_aplicar(id, v);
}

/* ---- encabezado ---- */
static void columna_bateria(void)
{
  if (s_ui.bat_hay)
    tft_enc_bateria(s_ui.lcd, s_ui.bat.mostrado, s_ui.bat.cargando);
  else
    tft_enc_sin_columna(s_ui.lcd);
}

/* Pasa la ultima lectura por el filtro; true si cambio lo que se muestra */
static bool bateria_tomar(void)
{
  uint8_t nivel;
  bool cargando;
  if (!interfaz_bat_tomar(&nivel, &cargando))
    return false;
  s_ui.bat_hay = true;
  return ui_bateria_actualizar(&s_ui.bat, nivel, cargando, HAL_GetTick());
}

static bool temperatura_vigente(void)
{
  float c;
  uint32_t t;
  return interfaz_temp_tomar(&c, &t) && ((uint32_t)(HAL_GetTick() - t) < INTERFAZ_TEMP_VIGENCIA_MS);
}

static void columna_temperatura(void)
{
  float c;
  if (interfaz_temp_tomar(&c, NULL))
    tft_enc_temperatura(s_ui.lcd, c);
}

/* ---- entradas ---- */
static void muestrear(void)
{
  interfaz_entrada_t ev[UI_ENTRADA_MAX];
  const uint8_t n = ui_entrada_muestrear(HAL_GetTick(), ev, UI_ENTRADA_MAX);
  for (uint8_t i = 0u; i < n; ++i)
    (void)interfaz_entrada(ev[i]);
}

/* ------------------------------------------------------------------ */
/* A) Pantalla                                                         */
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
      me->pantalla = PANT_SPLASH;
      poner_logo(me);
      tft_pant_splash(me->lcd);
      timer(&s_te_timeout, UI_SPLASH_MS, 0u);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      timer_parar(&s_te_timeout);
      return STATEMACHINE_HANDLED();
    case EV_TIMEOUT:
      return STATEMACHINE_TRANSITION(me, st_menu);
    default:
      return STATEMACHINE_IGNORED();   /* el encoder no hace nada */
  }
}

static StateResult_t st_menu(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  switch (e) {
    case SIG_ENTRY:
      me->pantalla = PANT_MENU;
      poner_logo(me);
      tft_pant_menu(me->lcd, me->opcion);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_HORARIO:
      me->opcion = (uint8_t)((me->opcion + 1u) % MENU_OPCIONES);
      tft_pant_menu_seleccion(me->lcd, me->opcion);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_ANTIHORARIO:
      me->opcion = (uint8_t)((me->opcion + MENU_OPCIONES - 1u) % MENU_OPCIONES);
      tft_pant_menu_seleccion(me->lcd, me->opcion);
      return STATEMACHINE_HANDLED();
    case EV_PULSAR:
      me->seccion = (tft_seccion_t)me->opcion;
      return STATEMACHINE_TRANSITION(me, st_ilustracion);
    default:
      return STATEMACHINE_IGNORED();
  }
}

static StateResult_t st_ilustracion(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  switch (e) {
    case SIG_ENTRY:
      me->pantalla = PANT_ILUSTRACION;
      poner_logo(me);
      tft_pant_ilustracion(me->lcd, me->seccion);
      timer(&s_te_timeout, UI_ILUSTRACION_MS, 0u);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      timer_parar(&s_te_timeout);
      return STATEMACHINE_HANDLED();
    case EV_TIMEOUT:
      switch (me->seccion) {
        case TFT_SECCION_GENERADOR:
          if (interfaz_gen_encendido())
            return STATEMACHINE_TRANSITION(me, st_gen_encendido);
          return STATEMACHINE_TRANSITION(me, st_gen_navegando);
        case TFT_SECCION_CALIDAD:
          me->med_modo = TFT_MED_CALIDAD;
          return STATEMACHINE_TRANSITION(me, st_med_espera);
        case TFT_SECCION_AJUSTES:
          return STATEMACHINE_TRANSITION(me, st_aj_navegando);
        case TFT_SECCION_INDUCTANCIA:
        default:
          me->med_modo = TFT_MED_INDUCTANCIA;
          return STATEMACHINE_TRANSITION(me, st_med_espera);
      }
    default:
      return STATEMACHINE_IGNORED();   /* el encoder no hace nada */
  }
}

static StateResult_t st_med_espera(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  switch (e) {
    case SIG_ENTRY: {
      const pantalla_t p = (TFT_MED_CALIDAD == me->med_modo) ? PANT_CALIDAD : PANT_INDUCTANCIA;
      if (p != me->pantalla) {         /* desde la ilustracion: sin medir */
        me->pantalla = p;
        tft_pant_med_dibujar(me->lcd, me->med_modo);
        me->med_estado = TFT_MED_VACIO;
        me->med_progreso = 0u;
      }
      me->med_volver = false;
      poner_franja(me, FR_MEDIR);
      return STATEMACHINE_HANDLED();
    }
    case EV_GIRO_HORARIO:
    case EV_GIRO_ANTIHORARIO:
      me->med_volver = !me->med_volver;
      poner_franja(me, me->med_volver ? FR_VOLVER : FR_MEDIR);
      return STATEMACHINE_HANDLED();
    case EV_PULSAR:
      if (me->med_volver)
        return STATEMACHINE_TRANSITION(me, st_menu);
      if (med_iniciar(me))
        return STATEMACHINE_TRANSITION(me, st_med_midiendo);
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();   /* EV_MED_DATOS viejos */
  }
}

static StateResult_t st_med_midiendo(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  switch (e) {
    case SIG_ENTRY:
      poner_franja(me, FR_MIDIENDO);
      med_mostrar(me, TFT_MED_BARRIENDO, 0u, NULL);   /* nunca valores viejos */
      timer(&s_te_timeout, INTERFAZ_MED_TIMEOUT_MS, 0u);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      timer_parar(&s_te_timeout);
      interfaz_med_en_curso(false);   /* desde aca los setters devuelven false */
      return STATEMACHINE_HANDLED();
    case EV_MED_DATOS: {
      interfaz_med_lectura_t l;
      if (!interfaz_med_tomar(&l))
        return STATEMACHINE_HANDLED();
      switch (l.tipo) {
        case INTERFAZ_MED_PROGRESO:
          med_mostrar(me, TFT_MED_BARRIENDO, l.progreso, NULL);
          return STATEMACHINE_HANDLED();
        case INTERFAZ_MED_RESULTADO:
          med_mostrar(me, TFT_MED_MEDIDO, 100u, &l.resultado);
          return STATEMACHINE_TRANSITION(me, st_med_espera);
        case INTERFAZ_MED_ERROR:
          med_mostrar(me, (INTERFAZ_MED_FUERA_DE_RANGO == l.error) ? TFT_MED_FUERA_DE_RANGO
                                                                   : TFT_MED_SIN_INDUCTOR,
                      0u, NULL);
          return STATEMACHINE_TRANSITION(me, st_med_espera);
        default:
          return STATEMACHINE_HANDLED();
      }
    }
    case EV_TIMEOUT: {
      const interfaz_med_ops_t *ops = interfaz_med_ops();
      interfaz_med_en_curso(false);   /* lo que publique al detenerse se descarta */
      if ((NULL != ops) && (NULL != ops->detener))
        ops->detener();
      med_mostrar(me, TFT_MED_SIN_RESPUESTA, 0u, NULL);
      registro("UI: la medicion no termino en %lu ms: NO RESPONSE\r\n",
               (unsigned long)INTERFAZ_MED_TIMEOUT_MS);
      return STATEMACHINE_TRANSITION(me, st_med_espera);
    }
    default:
      return STATEMACHINE_IGNORED();   /* el encoder no hace nada */
  }
}

static StateResult_t st_gen_navegando(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  tft_gen_vista_t *g = &me->gen;
  switch (e) {
    case SIG_ENTRY:
      if (PANT_GENERADOR != me->pantalla) {   /* desde la ilustracion */
        interfaz_gen_config(&g->cfg);
        g->foco = TFT_GEN_ENCENDER;
      }
      g->encendido = false;
      g->editando = false;
      g->visible = true;
      gen_mostrar(me);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_HORARIO:
      g->foco = (uint8_t)((g->foco + 1u) % TFT_GEN_ELEMENTOS);
      gen_mostrar(me);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_ANTIHORARIO:
      g->foco = (uint8_t)((g->foco + TFT_GEN_ELEMENTOS - 1u) % TFT_GEN_ELEMENTOS);
      gen_mostrar(me);
      return STATEMACHINE_HANDLED();
    case EV_PULSAR:
      if (TFT_GEN_ENCENDER == g->foco)
        return gen_encender(me) ? STATEMACHINE_TRANSITION(me, st_gen_encendido) : STATEMACHINE_HANDLED();
      if (TFT_GEN_VOLVER == g->foco)
        return STATEMACHINE_TRANSITION(me, st_menu);
      return STATEMACHINE_TRANSITION(me, st_gen_editando);
    case EV_GEN_ESTADO:
      if (interfaz_gen_encendido())
        return STATEMACHINE_TRANSITION(me, st_gen_encendido);
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();
  }
}

static StateResult_t st_gen_editando(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  tft_gen_vista_t *g = &me->gen;
  switch (e) {
    case SIG_ENTRY:
      g->editando = true;
      parpadeo_iniciar(&g->visible);
      gen_mostrar(me);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      parpadeo_parar(&g->visible);
      g->editando = false;
      return STATEMACHINE_HANDLED();
    case EV_PARPADEO:
      if (parpadeo_vencio(&g->visible))
        tft_pant_gen_actualizar(me->lcd, g);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_HORARIO:
    case EV_GIRO_ANTIHORARIO:
      gen_paso(me, (EV_GIRO_HORARIO == e) ? 1 : -1);
      parpadeo_girar(&g->visible);
      tft_pant_gen_actualizar(me->lcd, g);
      return STATEMACHINE_HANDLED();
    case EV_PULSAR:
      if (TFT_GEN_MULTIPLICADOR != g->foco)   /* el multiplicador es solo de la interfaz */
        gen_aplicar(me);
      return STATEMACHINE_TRANSITION(me, st_gen_navegando);
    case EV_GEN_ESTADO:
      if (interfaz_gen_encendido()) {    /* se descarta la edicion */
        interfaz_gen_config(&g->cfg);
        return STATEMACHINE_TRANSITION(me, st_gen_encendido);
      }
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();
  }
}

static StateResult_t st_gen_encendido(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  tft_gen_vista_t *g = &me->gen;
  switch (e) {
    case SIG_ENTRY:
      if (PANT_GENERADOR != me->pantalla)     /* desde la ilustracion */
        interfaz_gen_config(&g->cfg);
      g->encendido = true;
      g->foco = TFT_GEN_ENCENDER;
      g->editando = false;
      g->visible = true;
      gen_mostrar(me);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_HORARIO:
    case EV_GIRO_ANTIHORARIO:
      return STATEMACHINE_HANDLED();         /* foco trabado */
    case EV_PULSAR:
      return gen_apagar() ? STATEMACHINE_TRANSITION(me, st_gen_navegando) : STATEMACHINE_HANDLED();
    case EV_GEN_ESTADO:
      if (!interfaz_gen_encendido())
        return STATEMACHINE_TRANSITION(me, st_gen_navegando);
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();
  }
}

static StateResult_t st_aj_navegando(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  tft_aj_vista_t *a = &me->aj;
  switch (e) {
    case SIG_ENTRY:
      if (PANT_AJUSTES != me->pantalla)       /* desde la ilustracion */
        a->foco = 0u;
      a->editando = false;
      a->visible = true;
      aj_mostrar(me);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_HORARIO:
      a->foco = (uint8_t)((a->foco + 1u) % TFT_AJ_ELEMENTOS);
      aj_mostrar(me);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_ANTIHORARIO:
      a->foco = (uint8_t)((a->foco + TFT_AJ_ELEMENTOS - 1u) % TFT_AJ_ELEMENTOS);
      aj_mostrar(me);
      return STATEMACHINE_HANDLED();
    case EV_PULSAR:
      if (TFT_AJ_VOLVER == a->foco)
        return STATEMACHINE_TRANSITION(me, st_menu);
      return STATEMACHINE_TRANSITION(me, st_aj_editando);
    case EV_AJUSTE:
      aj_mostrar(me);                          /* ya se aplico: se redibuja */
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();
  }
}

static StateResult_t st_aj_editando(void * const me_, Event_t const e)
{
  ui_t *me = (ui_t *)me_;
  tft_aj_vista_t *a = &me->aj;
  switch (e) {
    case SIG_ENTRY:
      a->editando = true;
      parpadeo_iniciar(&a->visible);
      aj_mostrar(me);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      parpadeo_parar(&a->visible);
      a->editando = false;
      return STATEMACHINE_HANDLED();
    case EV_PARPADEO:
      if (parpadeo_vencio(&a->visible))
        tft_pant_aj_actualizar(me->lcd, a);
      return STATEMACHINE_HANDLED();
    case EV_GIRO_HORARIO:
    case EV_GIRO_ANTIHORARIO: {
      const interfaz_ajuste_t id = (interfaz_ajuste_t)a->foco;
      const int32_t antes = interfaz_ajuste_valor(id);
      const int32_t v = ui_val_ajuste(interfaz_ajuste_definicion(id), antes,
                                      (EV_GIRO_HORARIO == e) ? 1 : -1);
      if (v != antes)
        (void)interfaz_aj_aplicar(id, v);      /* en vivo; false: queda el anterior */
      parpadeo_girar(&a->visible);
      aj_mostrar(me);
      return STATEMACHINE_HANDLED();
    }
    case EV_PULSAR:
      return STATEMACHINE_TRANSITION(me, st_aj_navegando);
    case EV_AJUSTE:
      aj_mostrar(me);
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();
  }
}

/* ------------------------------------------------------------------ */
/* B) Encabezado                                                       */
/* ------------------------------------------------------------------ */

static StateResult_t st_enc_inicial(void * const me, Event_t const e)
{
  (void)e;
  return STATEMACHINE_TRANSITION(me, st_enc_bateria);
}

static StateResult_t st_enc_bateria(void * const me, Event_t const e)
{
  switch (e) {
    case SIG_ENTRY:
      columna_bateria();
      timer(&s_te_ciclo, UI_ENC_BATERIA_MS, 0u);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      timer_parar(&s_te_ciclo);
      return STATEMACHINE_HANDLED();
    case EV_BATERIA:
      if (bateria_tomar())
        columna_bateria();
      return STATEMACHINE_HANDLED();
    case EV_ENC_CICLO:
      if (temperatura_vigente())
        return STATEMACHINE_TRANSITION(me, st_enc_temperatura);
      timer(&s_te_ciclo, UI_ENC_BATERIA_MS, 0u);   /* sin temperatura: no alterna */
      return STATEMACHINE_HANDLED();
    default:
      return STATEMACHINE_IGNORED();   /* EV_TEMPERATURA: se muestra al alternar */
  }
}

static StateResult_t st_enc_temperatura(void * const me, Event_t const e)
{
  switch (e) {
    case SIG_ENTRY:
      columna_temperatura();
      timer(&s_te_fin, UI_ENC_TEMPERATURA_MS, 0u);
      return STATEMACHINE_HANDLED();
    case SIG_EXIT:
      timer_parar(&s_te_fin);
      return STATEMACHINE_HANDLED();
    case EV_TEMPERATURA:
      columna_temperatura();
      return STATEMACHINE_HANDLED();
    case EV_BATERIA:
      (void)bateria_tomar();           /* solo el filtro: se dibuja al volver */
      return STATEMACHINE_HANDLED();
    case EV_ENC_FIN:
      return STATEMACHINE_TRANSITION(me, st_enc_bateria);
    default:
      return STATEMACHINE_IGNORED();
  }
}

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */

/* Saca un TimeEvent de la lista (si se vuelve a iniciar, en los tests) y
 * lo deja listo con su senal */
static void te_preparar(TimeEvent_t *te, Event_t e)
{
  (void)TimeEvent_delete(te);
  TimeEvent_constructor(te, e);
}

void ui_maquina_iniciar(ili9341_t *lcd)
{
  interfaz_gen_config_t gen_inicial;

  interfaz_conectar(NULL, NULL);
  te_preparar(&s_te_muestreo, EV_MUESTREO);
  te_preparar(&s_te_timeout, EV_TIMEOUT);
  te_preparar(&s_te_parpadeo, EV_PARPADEO);
  te_preparar(&s_te_ciclo, EV_ENC_CICLO);
  te_preparar(&s_te_fin, EV_ENC_FIN);
  // te_preparar(&s_te_gradiente, EV_GRADIENTE);

  memset(&s_ui, 0, sizeof s_ui);
  s_ui.lcd = lcd;
  ui_val_config_inicial(&gen_inicial, &s_ui.gen.exponente);
  s_ui.gen.cfg = gen_inicial;
  ui_bateria_iniciar(&s_ui.bat);
  ui_entrada_iniciar(HAL_GetTick());

  tft_enc_iniciar(lcd);
  ActiveObject_constructor(&s_ui.super, st_inicial);
  ActiveObject_start(&s_ui.super, s_cola, UI_COLA_EVENTOS);   /* A: ENTRY del splash */
  StateMachine_constructor(&s_ui.enc, st_enc_inicial);
  StateMachine_init(&s_ui.enc);                                /* B: ENTRY de la bateria */
  interfaz_conectar(&s_ui.super, &gen_inicial);
  timer(&s_te_muestreo, UI_MUESTREO_MS, UI_MUESTREO_MS);
  // timer(&s_te_gradiente, FLAME_EFFECT_TRANSITION_TIME, FLAME_EFFECT_TRANSITION_TIME);
}

void ui_maquina_despachar(void)
{
  Event_t e;
  while (SIG_NONE != (e = ActiveObject_get_event(&s_ui.super))) {
    interfaz_evento_sacado(e);
    switch (e) {
      case EV_MUESTREO:
        muestrear();
        break;
      case EV_AJUSTE:
        aj_pendientes();                         /* en cualquier pantalla   */
        ActiveObject_dispatch(&s_ui.super, e);   /* USER SETTINGS redibuja  */
        break;
      case EV_TEMPERATURA:
      case EV_BATERIA:
      case EV_ENC_CICLO:
      case EV_ENC_FIN:
        StateMachine_dispatch(&s_ui.enc, e);
        break;
      // case EV_GRADIENTE:
        // drawGradientMenu(s_ui.lcd, false, 0u, TFT_CONTENIDO_Y);
        // break;
      default:
        ActiveObject_dispatch(&s_ui.super, e);
        break;
    }
  }
}

static ui_estado_t estado_a(void)
{
  static const struct {
    StateHandler_t st;
    ui_estado_t    est;
  } k[] = {
    { st_splash, UI_EST_SPLASH },             { st_menu, UI_EST_MENU },
    { st_ilustracion, UI_EST_ILUSTRACION },   { st_med_espera, UI_EST_MED_ESPERA },
    { st_med_midiendo, UI_EST_MED_MIDIENDO }, { st_gen_navegando, UI_EST_GEN_NAVEGANDO },
    { st_gen_editando, UI_EST_GEN_EDITANDO }, { st_gen_encendido, UI_EST_GEN_ENCENDIDO },
    { st_aj_navegando, UI_EST_AJ_NAVEGANDO }, { st_aj_editando, UI_EST_AJ_EDITANDO },
  };
  for (size_t i = 0u; i < sizeof k / sizeof k[0]; ++i)
    if (k[i].st == s_ui.super.m_super.m_state)
      return k[i].est;
  return UI_EST_OTRO;
}

void ui_maquina_info(ui_maquina_info_t *info)
{
  if (NULL == info)
    return;
  info->estado       = estado_a();
  info->encabezado   = (st_enc_bateria == s_ui.enc.m_state)       ? UI_ENC_BATERIA
                     : (st_enc_temperatura == s_ui.enc.m_state)   ? UI_ENC_TEMPERATURA
                                                                  : UI_ENC_OTRO;
  info->opcion       = s_ui.opcion;
  info->seccion      = (uint8_t)s_ui.seccion;
  info->med_modo     = s_ui.med_modo;
  info->med_volver   = s_ui.med_volver;
  info->med_estado   = s_ui.med_estado;
  info->med_progreso = s_ui.med_progreso;
  info->gen          = s_ui.gen;
  info->aj           = s_ui.aj;
  info->franja       = s_ui.franja;
  info->franja_color = s_ui.franja_color;
  info->bat_hay      = s_ui.bat_hay;
  info->bat_nivel    = s_ui.bat.mostrado;
  info->bat_cargando = s_ui.bat.cargando;
  info->descartadas  = interfaz_entradas_descartadas();
}
