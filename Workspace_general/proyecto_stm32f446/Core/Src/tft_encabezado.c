/*
 * tft_encabezado.c
 *
 * Franja superior (ver tft_encabezado.h).
 */

#include "tft_encabezado.h"

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_image.h"
#include "tft_ui.h"

#define LOGO_X       4
#define SEP_X        204
#define SEP_ALTO     30u
#define SEP_Y        TFT_ENC_CENTRADO_Y(SEP_ALTO)
#define LINEA_ALTO   2u

/* el logo (33 px), el texto, el separador y la bateria entran arriba de
 * la linea del pie */
_Static_assert(TFT_ENC_ALTO >= 40u, "franja demasiado baja para el logo");

/* rayo de 6x8, una fila por cadena */
static const char *const k_rayo[8] = {
  "....##", "...##.", "..##..", ".#####",
  "....#.", "...#..", "..#...", ".#....",
};

static ui_field_t s_texto;
static uint16_t s_icono[TFT_BAT_ANCHO * TFT_BAT_ALTO];

static uint16_t sw(uint16_t v)
{
  return (uint16_t)((uint16_t)(v << 8) | (uint16_t)(v >> 8));
}

uint16_t tft_enc_color_fondo(void)
{
  return tft_img_pixel(tft_img_pal(IMG_LOGO), 0, 0);
}

/* rectangulo lleno en el buffer del icono (color en bytes del SPI) */
static void rect(uint16_t *buf, int x, int y, int w, int h, uint16_t c)
{
  for (int yy = y; yy < y + h; ++yy)
    for (int xx = x; xx < x + w; ++xx)
      if ((xx >= 0) && (yy >= 0) && (xx < (int)TFT_BAT_ANCHO) && (yy < (int)TFT_BAT_ALTO))
        buf[yy * (int)TFT_BAT_ANCHO + xx] = c;
}

void tft_enc_icono_bateria(uint16_t *buf, uint8_t nivel, bool cargando, uint16_t fondo)
{
  if (NULL == buf)
    return;
  if (nivel > 4u)
    nivel = 4u;
  const uint16_t f = sw(fondo);
  /* rojo solo con 0 barras y sin carga */
  const uint16_t c = sw(((0u == nivel) && !cargando) ? TFT_COLOR_ALARMA : TFT_COLOR_TEXTO);

  rect(buf, 0, 0, TFT_BAT_ANCHO, TFT_BAT_ALTO, f);
  rect(buf, 0, 0, 24, 14, c);          /* contorno del cuerpo */
  rect(buf, 1, 1, 22, 12, f);
  rect(buf, 24, 4, 2, 6, c);           /* borne */

  if (cargando) {                      /* solo el rayo, sin barras */
    const uint16_t r = sw(TFT_COLOR_BAT_RAYO);
    for (int j = 0; j < 8; ++j)
      for (int i = 0; i < 6; ++i)
        if ('#' == k_rayo[j][i])
          rect(buf, 9 + i, 3 + j, 1, 1, r);
    return;
  }
  for (int i = 0; i < 4; ++i)
    rect(buf, 3 + i * 5, 3, 4, 8, sw((i < (int)nivel) ? TFT_COLOR_BAT_BARRA : TFT_COLOR_BAT_VACIA));
}

void tft_enc_bateria(ili9341_t *lcd, uint8_t nivel, bool cargando)
{
  if (NULL == lcd)
    return;
  tft_enc_icono_bateria(s_icono, nivel, cargando, tft_enc_color_fondo());
  tft_draw_buffer(lcd, TFT_BAT_X, TFT_BAT_Y, TFT_BAT_ANCHO, TFT_BAT_ALTO, s_icono);
}

void tft_enc_texto(ili9341_t *lcd, const char *texto, uint16_t color_texto)
{
  if ((NULL == lcd) || (NULL == texto))
    return;
  ui_field_set_colors(&s_texto, color_texto, tft_enc_color_fondo());
  ui_field_printf(&s_texto, "%s", texto);
  ui_field_render(lcd, &s_texto);
}

void tft_enc_dibujar(ili9341_t *lcd, const char *texto, uint16_t color_texto,
                     uint8_t nivel, bool cargando)
{
  if (NULL == lcd)
    return;
  const uint16_t fondo = tft_enc_color_fondo();

  ili9341_fill_rect(lcd, fondo, 0, 0, 240, (uint16_t)TFT_ENC_LINEA_Y);
  ili9341_fill_rect(lcd, TFT_COLOR_LINEA, 0, (int16_t)TFT_ENC_LINEA_Y, 240, LINEA_ALTO);
  if (NULL == texto) {
    const tft_imagen_pal_t *logo = tft_img_pal(IMG_LOGO);
    tft_img_dibujar(lcd, logo, LOGO_X, (int16_t)TFT_ENC_CENTRADO_Y(logo->alto));
  } else {
    ui_field_init(&s_texto, TFT_ENC_TEXTO_X, TFT_ENC_TEXTO_Y, TFT_ENC_TEXTO_MAX, &ili9341_font_11x18,
                  color_texto, fondo);
    tft_enc_texto(lcd, texto, color_texto);
  }
  ili9341_fill_rect(lcd, TFT_COLOR_SEPARADOR, SEP_X, (int16_t)SEP_Y, 1, SEP_ALTO);
  tft_enc_bateria(lcd, nivel, cargando);
}
