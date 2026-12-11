/*
 * tft_encabezado.c
 *
 * Encabezado de 80 px (ver tft_encabezado.h).
 */

#include "tft_encabezado.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ili9341_gfx.h"
#include "interfaz.h"       /* INTERFAZ_TEMP_ALARMA_C */
#include "tft_colores.h"
#include "tft_image.h"
#include "tft_ui.h"

#define FONDO  TFT_COLOR_ENC_FONDO

typedef enum { IZQ_NADA = 0, IZQ_LOGO, IZQ_FRANJA } izq_t;
typedef enum { COL_NADA = 0, COL_BATERIA, COL_TEMPERATURA } col_t;

static izq_t       s_izq;
static col_t       s_col;
static tft_capas_t s_capas_logo;      /* el fondo con el logo encima       */
static ui_field_t  s_franja;
static ui_field_t  s_temp_rotulo;
static ui_field_t  s_temp_valor;

void tft_enc_iniciar(ili9341_t *lcd)
{
  memset(&s_capas_logo, 0, sizeof s_capas_logo);
  s_capas_logo.color = FONDO;
  s_capas_logo.n = 1u;
  s_capas_logo.capa[0] = (tft_capa_t){ tft_img_pal(IMG_LOGO), (int16_t)TFT_ENC_LOGO_X,
                                       (int16_t)TFT_ENC_LOGO_Y, TFT_CAPA_OPACA, 0u };
  s_izq = IZQ_NADA;
  s_col = COL_NADA;
  if (NULL == lcd)
    return;
  ili9341_fill_rect(lcd, FONDO, 0, 0, TFT_PANTALLA_ANCHO, (uint16_t)TFT_ENC_LINEA_Y);
  ili9341_fill_rect(lcd, TFT_COLOR_LINEA, 0, (int16_t)TFT_ENC_LINEA_Y, TFT_PANTALLA_ANCHO,
                    (uint16_t)(TFT_ENC_ALTO - TFT_ENC_LINEA_Y));
}

void tft_enc_logo(ili9341_t *lcd)
{
  if ((NULL == lcd) || (IZQ_LOGO == s_izq))
    return;
  /* el logo y el fondo de alrededor de una vez: tapa la franja (y = 31..48) */
  tft_capas_dibujar(lcd, &s_capas_logo, 0, (int16_t)TFT_ENC_LOGO_Y, TFT_ENC_IZQ_ANCHO,
                    TFT_ENC_LOGO_ALTO);
  s_izq = IZQ_LOGO;
}

/* centra txt en el campo (ancho fijo: lo anterior queda tapado) */
static void centrado(ui_field_t *f, const char *txt)
{
  int libre = (int)f->len - (int)strlen(txt);
  if (libre < 0)
    libre = 0;
  ui_field_printf(f, "%*s%s%*s", libre / 2, "", txt, libre - libre / 2, "");
}

void tft_enc_franja(ili9341_t *lcd, const char *texto, uint16_t color)
{
  if ((NULL == lcd) || (NULL == texto))
    return;
  if (IZQ_FRANJA != s_izq) {
    /* lo del logo que el texto no tapa: arriba, abajo y la columna 187 */
    const uint16_t texto_h = ili9341_font_11x18.height;
    const int16_t  abajo = (int16_t)(TFT_ENC_TEXTO_Y + texto_h);
    const uint16_t ancho_txt = (uint16_t)(TFT_ENC_TEXTO_MAX * ili9341_font_11x18.width);
    ili9341_fill_rect(lcd, FONDO, 0, (int16_t)TFT_ENC_LOGO_Y, TFT_ENC_SEP_X,
                      (uint16_t)(TFT_ENC_TEXTO_Y - TFT_ENC_LOGO_Y));
    ili9341_fill_rect(lcd, FONDO, 0, abajo, TFT_ENC_SEP_X,
                      (uint16_t)(TFT_ENC_LOGO_Y + TFT_ENC_LOGO_ALTO - (uint16_t)abajo));
    ili9341_fill_rect(lcd, FONDO, (int16_t)(TFT_ENC_TEXTO_X + ancho_txt), (int16_t)TFT_ENC_TEXTO_Y,
                      (uint16_t)(TFT_ENC_SEP_X - TFT_ENC_TEXTO_X - ancho_txt), texto_h);
    /* el separador, tomado del logo */
    tft_capas_dibujar(lcd, &s_capas_logo, (int16_t)TFT_ENC_SEP_X, (int16_t)TFT_ENC_LOGO_Y,
                      TFT_ENC_SEP_ANCHO, TFT_ENC_LOGO_ALTO);
    ui_field_init(&s_franja, TFT_ENC_TEXTO_X, TFT_ENC_TEXTO_Y, TFT_ENC_TEXTO_MAX,
                  &ili9341_font_11x18, color, FONDO);
    s_izq = IZQ_FRANJA;
  }
  ui_field_set_colors(&s_franja, color, FONDO);
  centrado(&s_franja, texto);
  ui_field_render(lcd, &s_franja);
}

void tft_enc_bateria(ili9341_t *lcd, uint8_t nivel, bool cargando)
{
  static const img_pal_id_t k_bat[5] = { IMG_BAT_0, IMG_BAT_1, IMG_BAT_2, IMG_BAT_3, IMG_BAT_4 };
  if (NULL == lcd)
    return;
  if (nivel > 4u)
    nivel = 4u;
  /* opaca: tapa tambien la temperatura (esta adentro de su rectangulo) */
  tft_img_dibujar(lcd, tft_img_pal(cargando ? IMG_BAT_CARGANDO : k_bat[nivel]),
                  (int16_t)TFT_ENC_BAT_X, (int16_t)TFT_ENC_BAT_Y);
  s_col = COL_BATERIA;
}

void tft_enc_sin_columna(ili9341_t *lcd)
{
  if ((NULL == lcd) || (COL_NADA == s_col))
    return;
  ili9341_fill_rect(lcd, FONDO, (int16_t)TFT_ENC_BAT_X, (int16_t)TFT_ENC_BAT_Y, TFT_ENC_BAT_ANCHO,
                    TFT_ENC_BAT_ALTO);
  s_col = COL_NADA;
}

void tft_enc_temp_texto(char *dst, size_t n, float c)
{
  if ((NULL == dst) || (0u == n))
    return;
  if (isfinite(c)) {
    const float d = c * 10.0f;   /* decimas */
    if ((d > -99.5f) && (d < 999.5f)) {
      const long t = (long)(d + ((d >= 0.0f) ? 0.5f : -0.5f));
      if (t < 0)
        snprintf(dst, n, "-%ld.%ld", -t / 10, -t % 10);
      else
        snprintf(dst, n, "%ld.%ld", t / 10, t % 10);
      return;
    }
    if ((c > -999.5f) && (c < 9999.5f)) {
      snprintf(dst, n, "%ld", (long)(c + ((c >= 0.0f) ? 0.5f : -0.5f)));
      return;
    }
  }
  snprintf(dst, n, "%s", "--.-");
}

void tft_enc_temperatura(ili9341_t *lcd, float celsius)
{
  char txt[8];
  if (NULL == lcd)
    return;
  const uint16_t color = (celsius > (float)INTERFAZ_TEMP_ALARMA_C) ? TFT_COLOR_ALARMA : TFT_COLOR_TEXTO;

  if (COL_TEMPERATURA != s_col) {
    /* lo de la bateria que el texto no tapa: los costados y el medio */
    const ili9341_font_t *f = &ili9341_font_7x10;
    const uint16_t ancho_txt = (uint16_t)(TFT_ENC_TEMP_LARGO * f->width);
    const uint16_t der_x = (uint16_t)(TFT_ENC_TEMP_X + ancho_txt);
    ili9341_fill_rect(lcd, FONDO, (int16_t)TFT_ENC_BAT_X, (int16_t)TFT_ENC_BAT_Y,
                      (uint16_t)(TFT_ENC_TEMP_X - TFT_ENC_BAT_X), TFT_ENC_BAT_ALTO);
    ili9341_fill_rect(lcd, FONDO, (int16_t)der_x, (int16_t)TFT_ENC_BAT_Y,
                      (uint16_t)(TFT_ENC_BAT_X + TFT_ENC_BAT_ANCHO - der_x), TFT_ENC_BAT_ALTO);
    ili9341_fill_rect(lcd, FONDO, (int16_t)TFT_ENC_TEMP_X, (int16_t)(TFT_ENC_TEMP_Y1 + f->height),
                      ancho_txt, (uint16_t)(TFT_ENC_TEMP_Y2 - TFT_ENC_TEMP_Y1 - f->height));
    ui_field_init(&s_temp_rotulo, TFT_ENC_TEMP_X, TFT_ENC_TEMP_Y1, TFT_ENC_TEMP_LARGO, f,
                  TFT_COLOR_ROTULO, FONDO);
    ui_field_printf(&s_temp_rotulo, "%s", "Temp");
    ui_field_render(lcd, &s_temp_rotulo);
    ui_field_init(&s_temp_valor, TFT_ENC_TEMP_X, TFT_ENC_TEMP_Y2, TFT_ENC_TEMP_LARGO, f, color, FONDO);
    s_col = COL_TEMPERATURA;
  }
  tft_enc_temp_texto(txt, sizeof txt, celsius);
  ui_field_set_colors(&s_temp_valor, color, FONDO);
  ui_field_printf(&s_temp_valor, "%4s", txt);
  ui_field_render(lcd, &s_temp_valor);
}
