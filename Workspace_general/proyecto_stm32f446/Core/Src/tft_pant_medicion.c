/*
 * tft_pant_medicion.c
 *
 * Pantallas del inductometro y del Q-metro (ver tft_pant_medicion.h).
 */

#include "tft_pant_medicion.h"

#include <stdio.h>
#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_pantallas.h"
#include "tft_ui.h"
#include "ui_formato.h"

/* y relativas al contenido (geometria: ver tft_pant_medicion.h) */
#define CONT_Y          TFT_CONTENIDO_Y
#define TITULO_Y        (CONT_Y + 2u)
#define GRANDE_Y        (CONT_Y + 24u)
#define PANEL_X         12
#define PANEL_Y         (CONT_Y + 80u)
#define PANEL_ALTO      136u        /* caja ancha de 216x44 estirada */
#define ROTULO_X        32u
#define VALOR_X         98u
#define ESTADO_X        32u
#define ESTADO_Y        (CONT_Y + 185u)
#define ESTADO_LARGO    16u
#define BARRA_X         12
#define BARRA_Y         (CONT_Y + 224u)
#define BARRA_W         216u
#define SIMBOLO_X       4u
#define SIMBOLO_Y       (GRANDE_Y + 12u)
#define GRANDE_X        28u
#define GRANDE_LARGO    5u          /* "47.00", "1234", "----" */
#define UNIDAD_X        192u
#define UNIDAD_Y        (GRANDE_Y + 26u)   /* base alineada con el valor x2 */
#define UNIDAD_LARGO    2u          /* TFT_MU "H", "nH", "mH", "H" */
#define VALOR_LARGO     10u
#define BARRA_H         8u

#define FILAS_MAX       4u

/* y relativas al contenido */
typedef struct {
  const char *titulo;
  const char *simbolo;
  uint8_t     filas;
  const char *rotulo[FILAS_MAX];
  uint16_t    fila_y[FILAS_MAX];
} disposicion_t;

static const disposicion_t k_disp[2] = {
  { "INDUCTANCE METER", "L", 3u, { "f0", "C", "Rs", NULL }, { 95u, 123u, 151u, 0u } },
  { "QUALITY METER",    "Q", 4u, { "Rs", "f0", "XL", "L" }, { 93u, 115u, 137u, 159u } },
};

static tft_med_modo_t s_modo = TFT_MED_INDUCTANCIA;
static tft_capas_t s_capas;            /* menuBackground detras de todo */
static ui_field_t s_grande;
static ui_field_t s_unidad;
static ui_field_t s_valor[FILAS_MAX];
static ui_field_t s_estado;
static uint16_t   s_barra_ancho = 0xFFFFu;
static uint16_t   s_barra_color = 0u;

static void barra(ili9341_t *lcd, uint16_t ancho, uint16_t color)
{
  if ((ancho == s_barra_ancho) && ((0u == ancho) || (color == s_barra_color)))
    return;
  const int16_t y = (int16_t)BARRA_Y;
  if (ancho > 0u)
    ili9341_fill_rect(lcd, color, BARRA_X, y, ancho, BARRA_H);
  if (ancho < BARRA_W)
    ili9341_fill_rect(lcd, TFT_COLOR_BARRA_VACIA, (int16_t)(BARRA_X + ancho), y,
                      (uint16_t)(BARRA_W - ancho), BARRA_H);
  s_barra_ancho = ancho;
  s_barra_color = color;
}

/* valores sin resultado: guiones */
static void sin_valores(void)
{
  ui_field_printf(&s_grande, "%5s", UI_FMT_GUIONES);
  ui_field_printf(&s_unidad, "%s", "");
  for (uint8_t i = 0u; i < k_disp[s_modo].filas; ++i)
    ui_field_printf(&s_valor[i], "%10s", UI_FMT_GUIONES);
}

static void con_valores(const interfaz_med_resultado_t *r)
{
  char txt[UI_FIELD_MAX_LEN + 1u];

  if (TFT_MED_INDUCTANCIA == s_modo) {
    ui_cantidad_t q;
    (void)ui_fmt_ingenieria(&q, r->l_h, -9, 0, "H");
    ui_field_printf(&s_grande, "%5s", q.numero);
    ui_field_printf(&s_unidad, "%s", q.unidad);
    ui_fmt_frecuencia(txt, sizeof txt, r->f0_hz);
    ui_field_printf(&s_valor[0], "%10s", txt);
    ui_fmt_capacidad(txt, sizeof txt, r->c_f);
    ui_field_printf(&s_valor[1], "%10s", txt);
    ui_fmt_resistencia(txt, sizeof txt, r->rs_ohm);
    ui_field_printf(&s_valor[2], "%10s", txt);
  } else {
    ui_fmt_q(txt, sizeof txt, r->q);
    ui_field_printf(&s_grande, "%5s", txt);
    ui_field_printf(&s_unidad, "%s", "");
    ui_fmt_resistencia(txt, sizeof txt, r->rs_ohm);
    ui_field_printf(&s_valor[0], "%10s", txt);
    ui_fmt_frecuencia(txt, sizeof txt, r->f0_hz);
    ui_field_printf(&s_valor[1], "%10s", txt);
    ui_fmt_reactancia(txt, sizeof txt, r->xl_ohm);
    ui_field_printf(&s_valor[2], "%10s", txt);
    ui_fmt_inductancia(txt, sizeof txt, r->l_h);
    ui_field_printf(&s_valor[3], "%10s", txt);
  }
}

static void render(ili9341_t *lcd)
{
  ui_field_render(lcd, &s_grande);
  ui_field_render(lcd, &s_unidad);
  for (uint8_t i = 0u; i < k_disp[s_modo].filas; ++i)
    ui_field_render(lcd, &s_valor[i]);
  ui_field_render(lcd, &s_estado);
}

/* estado con texto fijo, sin valores y con la barra vacia */
static void aviso(ili9341_t *lcd, uint16_t color, const char *txt)
{
  ui_field_set_colors(&s_estado, color, TFT_COLOR_NEGRO);
  ui_field_printf(&s_estado, "%s", txt);
  sin_valores();
  barra(lcd, 0u, TFT_COLOR_BARRA_VACIA);
}

void tft_pant_med_actualizar(ili9341_t *lcd, tft_med_estado_t estado, uint8_t progreso,
                             const interfaz_med_resultado_t *r)
{
  if (NULL == lcd)
    return;
  if (progreso > 100u)
    progreso = 100u;

  switch (estado) {
    case TFT_MED_BARRIENDO:
      ui_field_set_colors(&s_estado, TFT_COLOR_PROGRESO, TFT_COLOR_NEGRO);
      ui_field_printf(&s_estado, "SWEEPING %3u%%", (unsigned)progreso);
      sin_valores();
      barra(lcd, (uint16_t)((BARRA_W * progreso) / 100u), TFT_COLOR_PROGRESO);
      break;
    case TFT_MED_MEDIDO:
      ui_field_set_colors(&s_estado, TFT_COLOR_OK, TFT_COLOR_NEGRO);
      ui_field_printf(&s_estado, "%s", "MEASURED");
      if (NULL != r)
        con_valores(r);
      else
        sin_valores();
      barra(lcd, BARRA_W, TFT_COLOR_OK);
      break;
    case TFT_MED_FUERA_DE_RANGO:
      aviso(lcd, TFT_COLOR_ALARMA, "OUT OF RANGE");
      break;
    case TFT_MED_SIN_INDUCTOR:
      aviso(lcd, TFT_COLOR_AVISO, "NO INDUCTOR");
      break;
    case TFT_MED_SIN_RESPUESTA:
      aviso(lcd, TFT_COLOR_ALARMA, "NO RESPONSE");
      break;
    case TFT_MED_VACIO:
    default:
      ui_field_printf(&s_estado, "%s", "");
      sin_valores();
      barra(lcd, 0u, TFT_COLOR_BARRA_VACIA);
      break;
  }
  render(lcd);
}

void tft_pant_med_dibujar(ili9341_t *lcd, tft_med_modo_t modo)
{
  if (NULL == lcd)
    return;
  s_modo = (TFT_MED_CALIDAD == modo) ? TFT_MED_CALIDAD : TFT_MED_INDUCTANCIA;
  const disposicion_t *d = &k_disp[s_modo];

  /* el fondo y, compuesto sobre el, todo el texto (sin rectangulos) */
  memset(&s_capas, 0, sizeof s_capas);
  s_capas.color = TFT_COLOR_NEGRO;
  s_capas.n = 2u;
  s_capas.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, (int16_t)CONT_Y, TFT_CAPA_OPACA, 0u };
  /* recuadro de las filas y el estado: el borde brilla sobre el fondo y
   * el interior queda negro (s_capas.color) */
  s_capas.capa[1] = (tft_capa_t){ tft_img_pal(IMG_CAJA_ANCHA), PANEL_X, (int16_t)PANEL_Y,
                                  TFT_CAPA_RECUADRO, PANEL_ALTO };
  tft_capas_dibujar(lcd, &s_capas, 0, (int16_t)CONT_Y, 240, TFT_CONTENIDO_ALTO);
  ui_texto_capas(lcd, (uint16_t)((240u - strlen(d->titulo) * 11u) / 2u), TITULO_Y, &ili9341_font_11x18,
                 TFT_COLOR_TEXTO, &s_capas, d->titulo);
  ui_texto_capas(lcd, SIMBOLO_X, SIMBOLO_Y, &ili9341_font_16x26, TFT_COLOR_ROTULO, &s_capas, d->simbolo);

  ui_field_init(&s_grande, GRANDE_X, GRANDE_Y, GRANDE_LARGO, &ili9341_font_16x26,
                TFT_COLOR_VALOR, TFT_COLOR_NEGRO);
  ui_field_set_escala(&s_grande, 2u);
  ui_field_set_capas(&s_grande, &s_capas);
  ui_field_init(&s_unidad, UNIDAD_X, UNIDAD_Y, UNIDAD_LARGO, &ili9341_font_16x26,
                TFT_COLOR_VALOR, TFT_COLOR_NEGRO);
  ui_field_set_capas(&s_unidad, &s_capas);
  for (uint8_t i = 0u; i < d->filas; ++i) {
    ui_texto_capas(lcd, ROTULO_X, (uint16_t)(CONT_Y + d->fila_y[i]), &ili9341_font_11x18, TFT_COLOR_ROTULO,
                   &s_capas, d->rotulo[i]);
    ui_field_init(&s_valor[i], VALOR_X, (uint16_t)(CONT_Y + d->fila_y[i]), VALOR_LARGO,
                  &ili9341_font_11x18, TFT_COLOR_TEXTO, TFT_COLOR_NEGRO);
    ui_field_set_capas(&s_valor[i], &s_capas);
  }
  ui_field_init(&s_estado, ESTADO_X, (uint16_t)ESTADO_Y, ESTADO_LARGO, &ili9341_font_11x18,
                TFT_COLOR_PROGRESO, TFT_COLOR_NEGRO);
  ui_field_set_capas(&s_estado, &s_capas);
  s_barra_ancho = 0xFFFFu;
  tft_pant_med_actualizar(lcd, TFT_MED_VACIO, 0u, NULL);
}
