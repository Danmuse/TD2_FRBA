/*
 * tft_pant_generador.c
 *
 * Pantalla del generador de senales (ver tft_pant_generador.h).
 */

/*
#include "tft_pant_generador.h"

#include <stdio.h>
#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_pantallas.h"
#include "tft_rre_ext.h"
#include "ui_formato.h"

#define N_CAMPOS   5u    // TFT_GEN_AMPLITUD .. TFT_GEN_FRECUENCIA
#define SIN_CAJA   N_CAMPOS
#define CONT_Y     TFT_CONTENIDO_Y

typedef struct {
  const char *rotulo;
  int16_t     x;
  uint16_t    y;
  uint16_t    w;
  uint16_t    h;
  bool        es_numero;
} caja_gen_t;

// Geometria de las 5 cajas dentro del area de contenido (y = 80..319)
static const caja_gen_t k_cajas[N_CAMPOS] = {
  { "AMPLITUDE",    4,  (CONT_Y + 4u),   112u, 58u, true  },
  { "OFFSET",     124,  (CONT_Y + 4u),   112u, 58u, true  },
  { "SIG. TYPE",    4,  (CONT_Y + 74u),  112u, 58u, false },
  { "MULTIPLIER", 124,  (CONT_Y + 74u),  112u, 58u, true  },
  { "FREQUENCY",   12,  (CONT_Y + 144u), 216u, 62u, true  },
};

static tft_gen_vista_t s_dibujado;

const char *tft_pant_gen_nombre_forma(interfaz_gen_forma_t forma)
{
  static const char *const k_nombres[INTERFAZ_GEN_FORMAS] = { "SINE", "SQUARE", "TRIANGLE" };
  return ((unsigned)forma < (unsigned)INTERFAZ_GEN_FORMAS) ? k_nombres[forma] : "?";
}

static uint8_t caja_con_foco(const tft_gen_vista_t *v)
{
  if (v->encendido || (v->foco < TFT_GEN_AMPLITUD) || (v->foco >= TFT_GEN_ELEMENTOS)) {
    return SIN_CAJA;
  }
  return (uint8_t)(v->foco - TFT_GEN_AMPLITUD);
}

static void formatear_valor_caja(uint8_t k, const tft_gen_vista_t *v, char *buf, size_t len)
{
  const bool oculto = v->editando && !v->visible && (v->foco == (k + TFT_GEN_AMPLITUD));
  if (oculto) {
    buf[0] = '\0';
    return;
  }

  switch (k + TFT_GEN_AMPLITUD) {
    case TFT_GEN_AMPLITUD:
      ui_fmt_amplitud(buf, len, v->cfg.amplitud_mvpp);
      break;
    case TFT_GEN_OFFSET:
      ui_fmt_offset(buf, len, v->cfg.offset_mv);
      break;
    case TFT_GEN_FORMA:
      snprintf(buf, len, "%s", tft_pant_gen_nombre_forma(v->cfg.forma));
      break;
    case TFT_GEN_MULTIPLICADOR:
      snprintf(buf, len, "x10^%u", (unsigned)v->exponente);
      break;
    case TFT_GEN_FRECUENCIA:
    default:
      ui_fmt_frec_gen(buf, len, v->cfg.frecuencia_hz);
      break;
  }
}

static void dibujar_caja_completa(ili9341_t *lcd, uint8_t k, const tft_gen_vista_t *v)
{
  char txt[24];
  const bool hover    = (!v->encendido) && (caja_con_foco(v) == k);
  const bool editando = v->editando && hover;
  const bool idle     = !v->encendido;

  ui_draw_chart_box(lcd, k_cajas[k].x, (int16_t)k_cajas[k].y,
                    k_cajas[k].w, k_cajas[k].h,
                    k_cajas[k].rotulo, hover, idle, false);

  formatear_valor_caja(k, v, txt, sizeof(txt));
  ui_display_chart_value(lcd, k_cajas[k].x, (int16_t)k_cajas[k].y,
                         k_cajas[k].w, k_cajas[k].h,
                         txt, k_cajas[k].es_numero, editando, idle);
}

static void actualizar_valor_caja(ili9341_t *lcd, uint8_t k, const tft_gen_vista_t *v)
{
  char txt[24];
  const bool hover    = (!v->encendido) && (caja_con_foco(v) == k);
  const bool editando = v->editando && hover;
  const bool idle     = !v->encendido;

  formatear_valor_caja(k, v, txt, sizeof(txt));
  ui_display_chart_value(lcd, k_cajas[k].x, (int16_t)k_cajas[k].y,
                         k_cajas[k].w, k_cajas[k].h,
                         txt, k_cajas[k].es_numero, editando, idle);
}

void tft_pant_gen_actualizar(ili9341_t *lcd, const tft_gen_vista_t *v)
{
  if ((NULL == lcd) || (NULL == v)) {
    return;
  }

  // Si cambio el estado encendido/apagado, redibuja todas las cajas (activas vs atenuadas)
  if (s_dibujado.encendido != v->encendido) {
    for (uint8_t k = 0u; k < N_CAMPOS; ++k) {
      dibujar_caja_completa(lcd, k, v);
    }
    s_dibujado = *v;
    return;
  }

  const uint8_t antes = caja_con_foco(&s_dibujado);
  const uint8_t ahora = caja_con_foco(v);

  if (antes != ahora) {
    if (SIN_CAJA != antes) {
      dibujar_caja_completa(lcd, antes, v);
    }
    if (SIN_CAJA != ahora) {
      dibujar_caja_completa(lcd, ahora, v);
    }
  } else if (SIN_CAJA != ahora) {
    // Misma caja con foco: solo refresca el valor interno (giro o parpadeo)
    actualizar_valor_caja(lcd, ahora, v);
  }

  s_dibujado = *v;
}

void tft_pant_gen_dibujar(ili9341_t *lcd, const tft_gen_vista_t *v)
{
  if ((NULL == lcd) || (NULL == v)) {
    return;
  }

  // Fondo negro limpio en toda el area de contenido
  ili9341_fill_rect(lcd, DEFAULT_BACKGROUND_COLOR, 0, (int16_t)CONT_Y, SCR_WD, TFT_CONTENIDO_ALTO);

  for (uint8_t k = 0u; k < N_CAMPOS; ++k) {
    dibujar_caja_completa(lcd, k, v);
  }

  s_dibujado = *v;
}
*/

#include "tft_pant_generador.h"

#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_image.h"
#include "tft_pantallas.h"
#include "tft_ui.h"
#include "ui_formato.h"

#define N_CAMPOS   5u    // TFT_GEN_AMPLITUD .. TFT_GEN_FRECUENCIA
#define SIN_CAJA   N_CAMPOS

// y relativas al contenido (se les suma TFT_CONTENIDO_Y)
typedef struct {
  const char *rotulo;
  uint16_t rx, ry;           // rotulo 11x18
  int16_t  cx, cy;           // recuadro
  bool     ancho;            // recuadro ancho (216x44)
  uint16_t vx, vy;           // valor
  uint8_t  vlargo;
  const ili9341_font_t *vfuente;
} campo_t;

static const campo_t k_campos[N_CAMPOS] = {
  { "AMPLITUDE",  10u, 6u,    4,  26, false, 16u,  39u,  8u, &ili9341_font_11x18 },
  { "OFFSET",     147u, 6u,   124, 26, false, 147u, 39u,  6u, &ili9341_font_11x18 },
  { "SIG. TYPE",  10u, 76u,   4,  96, false, 16u,  109u, 8u, &ili9341_font_11x18 },
  { "MULTIPLIER", 125u, 76u,  124, 96, false, 160u, 109u, 3u, &ili9341_font_11x18 },
  { "FREQUENCY",  70u, 146u,  12, 166, true,  40u,  175u, 10u, &ili9341_font_16x26 },
};

#define CONT_Y  TFT_CONTENIDO_Y

// exponente del multiplicador, en superindice
#define EXP_X  193u
#define EXP_Y  (CONT_Y + 106u)

// esquina del recuadro k en pantalla
static int16_t recuadro_y(uint8_t k)
{
  return (int16_t)(CONT_Y + (uint16_t)k_campos[k].cy);
}

static tft_capas_t s_capas;
static ui_field_t  s_rotulo[N_CAMPOS];
static ui_field_t  s_valor[N_CAMPOS];
static ui_field_t  s_exponente;
static tft_gen_vista_t s_dibujado;

static const tft_imagen_pal_t *recuadro(uint8_t k, bool rojo)
{
  if (k_campos[k].ancho)
    return tft_img_pal(rojo ? IMG_CAJA_ANCHA_ROJA : IMG_CAJA_ANCHA);
  return tft_img_pal(rojo ? IMG_CAJA_CHICA_ROJA : IMG_CAJA_CHICA);
}

const char *tft_pant_gen_nombre_forma(interfaz_gen_forma_t forma)
{
  static const char *const k_nombres[INTERFAZ_GEN_FORMAS] = { "SINE", "SQUARE", "TRIANGLE" };
  return ((unsigned)forma < (unsigned)INTERFAZ_GEN_FORMAS) ? k_nombres[forma] : "?";
}

// recuadro con foco (0..N_CAMPOS-1) o SIN_CAJA
static uint8_t caja_con_foco(const tft_gen_vista_t *v)
{
  if (v->encendido || (v->foco < TFT_GEN_AMPLITUD) || (v->foco >= TFT_GEN_ELEMENTOS))
    return SIN_CAJA;
  return (uint8_t)(v->foco - TFT_GEN_AMPLITUD);
}

// centra txt en un campo de ancho fijo
static void centrado(ui_field_t *f, const char *txt)
{
  int libre = (int)f->len - (int)strlen(txt);
  if (libre < 0)
    libre = 0;
  ui_field_printf(f, "%*s%s%*s", libre / 2, "", txt, libre - libre / 2, "");
}

// contenido de los valores segun la vista (solo RAM)
static void valores(const tft_gen_vista_t *v)
{
  char txt[UI_FIELD_MAX_LEN + 1u];
  for (uint8_t k = 0u; k < N_CAMPOS; ++k) {
    const bool oculto = v->editando && !v->visible && (v->foco == k + TFT_GEN_AMPLITUD);
    ui_field_t *f = &s_valor[k];
    switch (k + TFT_GEN_AMPLITUD) {
      case TFT_GEN_AMPLITUD:
        ui_fmt_amplitud(txt, sizeof txt, v->cfg.amplitud_mvpp);
        ui_field_printf(f, "%8s", oculto ? "" : txt);
        break;
      case TFT_GEN_OFFSET:
        ui_fmt_offset(txt, sizeof txt, v->cfg.offset_mv);
        ui_field_printf(f, "%6s", oculto ? "" : txt);
        break;
      case TFT_GEN_FORMA:
        centrado(f, oculto ? "" : tft_pant_gen_nombre_forma(v->cfg.forma));
        break;
      case TFT_GEN_MULTIPLICADOR:
        ui_field_printf(f, "%s", "x10");   // fijo; parpadea el exponente
        ui_field_printf(&s_exponente, "%u", (unsigned)v->exponente);
        if (oculto)
          ui_field_printf(&s_exponente, "%s", " ");
        break;
      case TFT_GEN_FRECUENCIA:
      default:
        ui_fmt_frec_gen(txt, sizeof txt, v->cfg.frecuencia_hz);
        ui_field_printf(f, "%10s", oculto ? "" : txt);
        break;
    }
  }
}

static void render_campo(ili9341_t *lcd, uint8_t k)
{
  ui_field_render(lcd, &s_rotulo[k]);
  ui_field_render(lcd, &s_valor[k]);
  if (TFT_GEN_MULTIPLICADOR == k + TFT_GEN_AMPLITUD)
    ui_field_render(lcd, &s_exponente);
}

// pone el recuadro k normal o rojo y lo redibuja con su valor encima
static void foco_campo(ili9341_t *lcd, uint8_t k, bool rojo)
{
  const tft_imagen_pal_t *img = recuadro(k, rojo);
  s_capas.capa[1u + k].img = img;
  tft_capas_dibujar(lcd, &s_capas, k_campos[k].cx, recuadro_y(k), img->ancho, img->alto);
  ui_field_set_colors(&s_rotulo[k], rojo ? TFT_COLOR_FOCO : TFT_COLOR_TEXTO, TFT_COLOR_NEGRO);
  ui_field_invalidate(&s_valor[k]);
  if (TFT_GEN_MULTIPLICADOR == k + TFT_GEN_AMPLITUD)
    ui_field_invalidate(&s_exponente);
  render_campo(lcd, k);
}

void tft_pant_gen_actualizar(ili9341_t *lcd, const tft_gen_vista_t *v)
{
  if ((NULL == lcd) || (NULL == v))
    return;

  const uint8_t antes = caja_con_foco(&s_dibujado);
  const uint8_t ahora = caja_con_foco(v);
  if (antes != ahora) {
    if (SIN_CAJA != antes)
      foco_campo(lcd, antes, false);
    if (SIN_CAJA != ahora)
      foco_campo(lcd, ahora, true);
  }

  valores(v);
  for (uint8_t k = 0u; k < N_CAMPOS; ++k)
    render_campo(lcd, k);
  s_dibujado = *v;
}

void tft_pant_gen_dibujar(ili9341_t *lcd, const tft_gen_vista_t *v)
{
  if ((NULL == lcd) || (NULL == v))
    return;
  const uint8_t caja = caja_con_foco(v);

  memset(&s_capas, 0, sizeof s_capas);
  s_capas.color = TFT_COLOR_NEGRO;
  s_capas.n = (uint8_t)(1u + N_CAMPOS);
  s_capas.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, (int16_t)CONT_Y, TFT_CAPA_OPACA, 0u };
  for (uint8_t k = 0u; k < N_CAMPOS; ++k) {
    const bool rojo = (k == caja);
    // el borde brilla sobre el fondo y el interior queda negro (s_capas.color)
    s_capas.capa[1u + k] = (tft_capa_t){ recuadro(k, rojo), k_campos[k].cx, recuadro_y(k),
                                         TFT_CAPA_RECUADRO, 0u };
    ui_field_init(&s_rotulo[k], k_campos[k].rx, (uint16_t)(CONT_Y + k_campos[k].ry),
                  (uint8_t)strlen(k_campos[k].rotulo), &ili9341_font_11x18,
                  rojo ? TFT_COLOR_FOCO : TFT_COLOR_TEXTO, TFT_COLOR_NEGRO);
    ui_field_set_capas(&s_rotulo[k], &s_capas);
    ui_field_printf(&s_rotulo[k], "%s", k_campos[k].rotulo);
    ui_field_init(&s_valor[k], k_campos[k].vx, (uint16_t)(CONT_Y + k_campos[k].vy), k_campos[k].vlargo,
                  k_campos[k].vfuente, TFT_COLOR_VALOR, TFT_COLOR_NEGRO);
    ui_field_set_capas(&s_valor[k], &s_capas);
  }
  ui_field_init(&s_exponente, EXP_X, EXP_Y, 1u, &ili9341_font_7x10, TFT_COLOR_VALOR, TFT_COLOR_NEGRO);
  ui_field_set_capas(&s_exponente, &s_capas);

  tft_capas_dibujar(lcd, &s_capas, 0, (int16_t)CONT_Y, 240, TFT_CONTENIDO_ALTO);
  valores(v);
  for (uint8_t k = 0u; k < N_CAMPOS; ++k)
    render_campo(lcd, k);
  s_dibujado = *v;
}

