/*
 * tft_pant_medicion.c
 *
 * Pantallas del inductometro y del Q-metro (ver tft_pant_medicion.h).
 */

/*
 * tft_pant_medicion.c
 *
 * Pantallas del inductometro y del Q-metro con estilo RRE unificado.
 */

/*
#include "tft_pant_medicion.h"

#include <stdio.h>
#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_pantallas.h"
#include "tft_rre_ext.h"
#include "ui_formato.h"

#define CONT_Y          TFT_CONTENIDO_Y
#define BOX_MAIN_X      12
#define BOX_MAIN_Y      (CONT_Y + 2u)
#define BOX_MAIN_W      216u
#define BOX_MAIN_H      74u

#define BOX_STAT_X      12
#define BOX_STAT_Y      (CONT_Y + 80u)
#define BOX_STAT_W      216u
#define BOX_STAT_H      134u

#define ROTULO_X        26
#define VALOR_DER_X     214
#define ESTADO_Y        (CONT_Y + 216u)
#define BARRA_X         12
#define BARRA_Y         (CONT_Y + 234u)
#define BARRA_W         216u
#define BARRA_H         5u
#define FILAS_MAX       4u

typedef struct {
  const char *titulo_principal;
  const char *titulo_estadisticos;
  uint8_t     filas;
  const char *rotulo[FILAS_MAX];
  uint16_t    fila_y[FILAS_MAX];
} disposicion_t;

static const disposicion_t k_disp[2] = {
  { "INDUCTANCE (L)",     "RESONANCE STATS", 3u, { "f0", "C",  "Rs", NULL }, { 102u, 134u, 166u, 0u   } },
  { "QUALITY FACTOR (Q)", "Q-METER STATS",   4u, { "Rs", "f0", "XL", "L"  }, { 98u,  124u, 150u, 176u } },
};

static tft_med_modo_t s_modo = TFT_MED_INDUCTANCIA;
static uint16_t       s_barra_ancho = 0xFFFFu;
static uint16_t       s_barra_color = 0u;

static void barra(ili9341_t *lcd, uint16_t ancho, uint16_t color)
{
  if ((ancho == s_barra_ancho) && ((0u == ancho) || (color == s_barra_color))) {
    return;
  }
  const int16_t y = (int16_t)BARRA_Y;
  if (ancho > 0u) {
    ili9341_fill_rect(lcd, color, BARRA_X, y, ancho, BARRA_H);
  }
  if (ancho < BARRA_W) {
    ili9341_fill_rect(lcd, TFT_COLOR_BARRA_VACIA, (int16_t)(BARRA_X + ancho), y,
                      (uint16_t)(BARRA_W - ancho), BARRA_H);
  }
  s_barra_ancho = ancho;
  s_barra_color = color;
}

// Imprime un estadistico alineado a la derecha dentro de la caja inferior
static void imprimir_stat_der(ili9341_t *lcd, uint16_t y_rel, const char *txt)
{
  const int16_t y = (int16_t)(CONT_Y + y_rel - 2u);
  // Borra solo el area de valor derecho (x = 90..216) sin tocar el rotulo izquierdo
  ili9341_fill_rect(lcd, BACKGROUND_CHARTS_COLOR, 90, y, 126u, 22u);

  configFont(&g_font, &rreInstance_Bold13x20v, TEXT_CHARTS_ACTIVE_COLOR,
             1u, 1u, 1u, LETTER_SPACING_SIZE, 11u, BACKGROUND_CHARTS_COLOR, true);
  int w = rre_str_width(&g_font, txt);
  int x = VALOR_DER_X - w;
  if (x < 92) {
    x = 92;
  }
  rre_print_str(&g_font, x, y, txt);
}

// Imprime el valor principal (L o Q) centrado en la caja superior
static void imprimir_valor_principal(ili9341_t *lcd, const char *numero, const char *unidad)
{
  char completo[24];
  if ((NULL != unidad) && (unidad[0] != '\0')) {
    snprintf(completo, sizeof(completo), "%s %s", numero, unidad);
  } else {
    snprintf(completo, sizeof(completo), "%s", numero);
  }

  // Limpia centro de la caja superior respetando los bordes degradados
  ili9341_fill_rect(lcd, BACKGROUND_CHARTS_COLOR,
                    (int16_t)(BOX_MAIN_X + 6), (int16_t)(BOX_MAIN_Y + 24u),
                    (uint16_t)(BOX_MAIN_W - 12u), 38u);

  configFont(&g_font, &rreInstance_Bold13x20v, TEXT_CHARTS_ACTIVE_COLOR,
             2u, 2u, 1u, LETTER_SPACING_SIZE, 11u, BACKGROUND_CHARTS_COLOR, true);
  int w = rre_str_width(&g_font, completo);
  // Si el texto en escala 2x es muy ancho, baja automaticamente a escala 1x
  if (w > (int)(BOX_MAIN_W - 16u)) {
    configFont(&g_font, &rreInstance_Bold13x20v, TEXT_CHARTS_ACTIVE_COLOR,
               1u, 2u, 1u, LETTER_SPACING_SIZE, 11u, BACKGROUND_CHARTS_COLOR, true);
    w = rre_str_width(&g_font, completo);
  }
  int x = BOX_MAIN_X + ((int)BOX_MAIN_W - w) / 2;
  int y = (int)BOX_MAIN_Y + 26;
  rre_print_str(&g_font, x, y, completo);
}

static void sin_valores(ili9341_t *lcd)
{
  const disposicion_t *d = &k_disp[s_modo];
  imprimir_valor_principal(lcd, UI_FMT_GUIONES, "");
  for (uint8_t i = 0u; i < d->filas; ++i) {
    imprimir_stat_der(lcd, d->fila_y[i], UI_FMT_GUIONES);
  }
}

static void con_valores(ili9341_t *lcd, const interfaz_med_resultado_t *r)
{
  char txt[24];
  const disposicion_t *d = &k_disp[s_modo];

  if (TFT_MED_INDUCTANCIA == s_modo) {
    ui_cantidad_t q;
    (void)ui_fmt_ingenieria(&q, r->l_h, -9, 0, "H");
    imprimir_valor_principal(lcd, q.numero, q.unidad);

    ui_fmt_frecuencia(txt, sizeof(txt), r->f0_hz);
    imprimir_stat_der(lcd, d->fila_y[0], txt);

    ui_fmt_capacidad(txt, sizeof(txt), r->c_f);
    imprimir_stat_der(lcd, d->fila_y[1], txt);

    ui_fmt_resistencia(txt, sizeof(txt), r->rs_ohm);
    imprimir_stat_der(lcd, d->fila_y[2], txt);
  } else {
    ui_fmt_q(txt, sizeof(txt), r->q);
    imprimir_valor_principal(lcd, txt, "");

    ui_fmt_resistencia(txt, sizeof(txt), r->rs_ohm);
    imprimir_stat_der(lcd, d->fila_y[0], txt);

    ui_fmt_frecuencia(txt, sizeof(txt), r->f0_hz);
    imprimir_stat_der(lcd, d->fila_y[1], txt);

    ui_fmt_reactancia(txt, sizeof(txt), r->xl_ohm);
    imprimir_stat_der(lcd, d->fila_y[2], txt);

    ui_fmt_inductancia(txt, sizeof(txt), r->l_h);
    imprimir_stat_der(lcd, d->fila_y[3], txt);
  }
}

static void mostrar_estado_texto(ili9341_t *lcd, uint16_t color, const char *txt)
{
  ili9341_fill_rect(lcd, DEFAULT_BACKGROUND_COLOR, 0, (int16_t)ESTADO_Y, SCR_WD, 16u);
  if ((NULL != txt) && (txt[0] != '\0')) {
    configFont(&g_font, &rreInstance_12x16, color,
               1u, 1u, 1u, LETTER_SPACING_SIZE, 6u, DEFAULT_BACKGROUND_COLOR, true);
    rre_print_str(&g_font, ALIGN_CENTER, (int)ESTADO_Y, txt);
  }
}

static void aviso(ili9341_t *lcd, uint16_t color, const char *txt)
{
  mostrar_estado_texto(lcd, color, txt);
  sin_valores(lcd);
  barra(lcd, 0u, TFT_COLOR_BARRA_VACIA);
}

void tft_pant_med_actualizar(ili9341_t *lcd, tft_med_estado_t estado, uint8_t progreso,
                             const interfaz_med_resultado_t *r)
{
  char txt_prog[24];
  if (NULL == lcd) {
    return;
  }
  if (progreso > 100u) {
    progreso = 100u;
  }

  switch (estado) {
    case TFT_MED_BARRIENDO:
      snprintf(txt_prog, sizeof(txt_prog), "SWEEPING %u%%", (unsigned)progreso);
      mostrar_estado_texto(lcd, TFT_COLOR_PROGRESO, txt_prog);
      sin_valores(lcd);
      barra(lcd, (uint16_t)((BARRA_W * progreso) / 100u), TFT_COLOR_PROGRESO);
      break;
    case TFT_MED_MEDIDO:
      mostrar_estado_texto(lcd, TFT_COLOR_OK, "MEASURED");
      if (NULL != r) {
        con_valores(lcd, r);
      } else {
        sin_valores(lcd);
      }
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
      mostrar_estado_texto(lcd, TFT_COLOR_TEXTO, "");
      sin_valores(lcd);
      barra(lcd, 0u, TFT_COLOR_BARRA_VACIA);
      break;
  }
}

void tft_pant_med_dibujar(ili9341_t *lcd, tft_med_modo_t modo)
{
  if (NULL == lcd) {
    return;
  }
  s_modo = (TFT_MED_CALIDAD == modo) ? TFT_MED_CALIDAD : TFT_MED_INDUCTANCIA;
  const disposicion_t *d = &k_disp[s_modo];

  // 1. Limpia el area de contenido
  ili9341_fill_rect(lcd, DEFAULT_BACKGROUND_COLOR, 0, (int16_t)CONT_Y, SCR_WD, TFT_CONTENIDO_ALTO);

  // 2. Caja superior (L o Q) con el degradado dinamico del header (with_header_gradient = true)
  ui_draw_chart_box(lcd, BOX_MAIN_X, (int16_t)BOX_MAIN_Y, BOX_MAIN_W, BOX_MAIN_H,
                    d->titulo_principal, true, true, true);

  // 3. Caja inferior para estadisticos
  ui_draw_chart_box(lcd, BOX_STAT_X, (int16_t)BOX_STAT_Y, BOX_STAT_W, BOX_STAT_H,
                    d->titulo_estadisticos, false, true, false);

  // 4. Rotulos fijos a la izquierda en gris claro (mismo color que "PRESS TO SELECT")
  configFont(&g_font, &rreInstance_12x16, TITLE_CHARTS_IDLE_COLOR,
             1u, 1u, 1u, LETTER_SPACING_SIZE, 6u, BACKGROUND_CHARTS_COLOR, true);
  for (uint8_t i = 0u; i < d->filas; ++i) {
    rre_print_str(&g_font, ROTULO_X, (int)(CONT_Y + d->fila_y[i]), d->rotulo[i]);
  }

  s_barra_ancho = 0xFFFFu;
  tft_pant_med_actualizar(lcd, TFT_MED_VACIO, 0u, NULL);
}
*/


#include "tft_pant_medicion.h"

#include <stdio.h>
#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_pantallas.h"
#include "tft_ui.h"
#include "ui_formato.h"

// y relativas al contenido (geometria: ver tft_pant_medicion.h)
#define CONT_Y          TFT_CONTENIDO_Y
#define TITULO_Y        (CONT_Y + 2u)
#define GRANDE_Y        (CONT_Y + 24u)
#define PANEL_X         12
#define PANEL_Y         (CONT_Y + 80u)
#define PANEL_ALTO      136u        // caja ancha de 216x44 estirada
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
#define GRANDE_LARGO    5u          // "47.00", "1234", "----"
#define UNIDAD_X        192u
#define UNIDAD_Y        (GRANDE_Y + 26u)   // base alineada con el valor x2
#define UNIDAD_LARGO    2u          // TFT_MU "H", "nH", "mH", "H"
#define VALOR_LARGO     10u
#define BARRA_H         8u

#define FILAS_MAX       4u

// y relativas al contenido
typedef struct {
  const char *titulo;
  const char *simbolo;
  uint8_t     filas;
  const char *rotulo[FILAS_MAX];
  uint16_t    fila_y[FILAS_MAX];
} disposicion_t;

static const disposicion_t k_disp[2] = {
  { "", "L", 3u, { "f0", "C", "Rs", NULL }, { 95u, 123u, 151u, 0u } },
  { "", "Q", 4u, { "Rs", "f0", "XL", "L" }, { 93u, 115u, 137u, 159u } },
};

static tft_med_modo_t s_modo = TFT_MED_INDUCTANCIA;
static tft_capas_t s_capas;            // menuBackground detras de todo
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

// valores sin resultado: guiones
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

// estado con texto fijo, sin valores y con la barra vacia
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

  // el fondo y, compuesto sobre el, todo el texto (sin rectangulos)
  memset(&s_capas, 0, sizeof s_capas);
  s_capas.color = TFT_COLOR_NEGRO;
  s_capas.n = 2u;
  s_capas.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, (int16_t)CONT_Y, TFT_CAPA_OPACA, 0u };
  // recuadro de las filas y el estado: el borde brilla sobre el fondo y el interior queda negro (s_capas.color)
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

