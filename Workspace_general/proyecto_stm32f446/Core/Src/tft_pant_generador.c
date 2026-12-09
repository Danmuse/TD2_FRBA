/*
 * tft_pant_generador.c
 *
 * Pantalla del generador de senales (ver tft_pant_generador.h).
 */

#include "tft_pant_generador.h"

#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_encabezado.h"
#include "tft_image.h"
#include "tft_pantallas.h"
#include "tft_ui.h"
#include "ui_formato.h"

#define N_CAMPOS   5u    /* TFT_GEN_AMPLITUD .. TFT_GEN_FRECUENCIA */

/* y relativas al contenido (se les suma TFT_CONTENIDO_Y) */
typedef struct {
  const char *rotulo;
  uint16_t rx, ry;           /* rotulo 11x18                 */
  int16_t  cx, cy;           /* recuadro                     */
  bool     ancho;            /* recuadro ancho (216x44)      */
  uint16_t vx, vy;           /* valor                        */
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

/* exponente del multiplicador, en superindice */
#define EXP_X  193u
#define EXP_Y  (CONT_Y + 106u)

/* esquina del recuadro k en pantalla */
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

const char *tft_pant_gen_texto_franja(const tft_gen_vista_t *v)
{
  if (v->aviso)
    return "TURN OFF FIRST";
  return v->encendido ? "PRESS TO TURN OFF" : "PRESS TO TURN ON";
}

static uint16_t color_franja(const tft_gen_vista_t *v)
{
  return (TFT_GEN_FRANJA == v->foco) ? TFT_COLOR_FOCO : TFT_COLOR_TEXTO;
}

/* centra txt en un campo de ancho fijo */
static void centrado(ui_field_t *f, const char *txt)
{
  int libre = (int)f->len - (int)strlen(txt);
  if (libre < 0)
    libre = 0;
  ui_field_printf(f, "%*s%s%*s", libre / 2, "", txt, libre - libre / 2, "");
}

/* contenido de los valores segun la vista (solo RAM) */
static void valores(const tft_gen_vista_t *v)
{
  char txt[UI_FIELD_MAX_LEN + 1u];
  for (uint8_t k = 0u; k < N_CAMPOS; ++k) {
    const bool oculto = v->editando && !v->visible && (v->foco == k + 1u);
    ui_field_t *f = &s_valor[k];
    switch (k + 1u) {
      case TFT_GEN_AMPLITUD:
        ui_fmt_amplitud(txt, sizeof txt, v->cfg.amplitud_mvpp);
        ui_field_printf(f, "%8s", oculto ? "" : txt);
        break;
      case TFT_GEN_OFFSET:
        ui_fmt_offset(txt, sizeof txt, v->cfg.offset_mv);
        ui_field_printf(f, "%6s", oculto ? "" : txt);
        break;
      case TFT_GEN_FORMA:
        centrado(f, oculto ? "" : srv_gen_nombre_forma(v->cfg.forma));
        break;
      case TFT_GEN_MULTIPLICADOR:
        ui_field_printf(f, "%s", "x10");   /* fijo; parpadea el exponente */
        ui_field_printf(&s_exponente, "%u", (unsigned)v->cfg.exponente);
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
  if (TFT_GEN_MULTIPLICADOR == k + 1u)
    ui_field_render(lcd, &s_exponente);
}

/* pone el recuadro k normal o rojo y lo redibuja con su valor encima */
static void foco_campo(ili9341_t *lcd, uint8_t k, bool rojo)
{
  const tft_imagen_pal_t *img = recuadro(k, rojo);
  s_capas.capa[1u + k].img = img;
  tft_capas_dibujar(lcd, &s_capas, k_campos[k].cx, recuadro_y(k), img->ancho, img->alto);
  ui_field_set_colors(&s_rotulo[k], rojo ? TFT_COLOR_FOCO : TFT_COLOR_TEXTO, TFT_COLOR_NEGRO);
  ui_field_invalidate(&s_valor[k]);
  if (TFT_GEN_MULTIPLICADOR == k + 1u)
    ui_field_invalidate(&s_exponente);
  render_campo(lcd, k);
}

void tft_pant_gen_actualizar(ili9341_t *lcd, const tft_gen_vista_t *v)
{
  if ((NULL == lcd) || (NULL == v))
    return;

  if (v->foco != s_dibujado.foco) {
    if ((s_dibujado.foco >= 1u) && (s_dibujado.foco < TFT_GEN_ELEMENTOS))
      foco_campo(lcd, (uint8_t)(s_dibujado.foco - 1u), false);
    if ((v->foco >= 1u) && (v->foco < TFT_GEN_ELEMENTOS))
      foco_campo(lcd, (uint8_t)(v->foco - 1u), true);
  }
  if ((v->foco != s_dibujado.foco) || (v->encendido != s_dibujado.encendido) ||
      (v->aviso != s_dibujado.aviso))
    tft_enc_texto(lcd, tft_pant_gen_texto_franja(v), color_franja(v));

  valores(v);
  for (uint8_t k = 0u; k < N_CAMPOS; ++k)
    render_campo(lcd, k);
  s_dibujado = *v;
}

void tft_pant_gen_dibujar(ili9341_t *lcd, const tft_gen_vista_t *v, uint8_t nivel_bat, bool cargando)
{
  if ((NULL == lcd) || (NULL == v))
    return;

  memset(&s_capas, 0, sizeof s_capas);
  s_capas.color = TFT_COLOR_NEGRO;
  s_capas.n = (uint8_t)(1u + N_CAMPOS);
  s_capas.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, (int16_t)CONT_Y, TFT_CAPA_OPACA, 0u };
  for (uint8_t k = 0u; k < N_CAMPOS; ++k) {
    const bool rojo = (v->foco == k + 1u);
    /* el borde brilla sobre el fondo y el interior queda negro (s_capas.color) */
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

  tft_enc_dibujar(lcd, tft_pant_gen_texto_franja(v), color_franja(v), nivel_bat, cargando);
  tft_capas_dibujar(lcd, &s_capas, 0, (int16_t)CONT_Y, 240, TFT_CONTENIDO_ALTO);
  valores(v);
  for (uint8_t k = 0u; k < N_CAMPOS; ++k)
    render_campo(lcd, k);
  s_dibujado = *v;
}
