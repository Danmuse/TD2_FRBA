/*
 * tft_ayuda.c
 *
 * Linea de ayuda al pie (ver tft_ayuda.h).
 */

#include "tft_ayuda.h"

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_ui.h"
#include "ui_config.h"

#define MARCA_X    (TFT_AYUDA_BARRA_X + (TFT_AYUDA_BARRA_W * UI_PULSACION_LARGA_MS) / UI_PULSACION_MUY_LARGA_MS)
#define MARCA_ALTO 8u

/* separador (1) + texto (10) + 1 + marca (8) */
_Static_assert(TFT_AYUDA_ALTO >= 20u, "linea de ayuda demasiado baja");

static ui_field_t s_texto;
static uint16_t s_ancho = 0xFFFFu;    /* ancho dibujado (0xFFFF: desconocido) */
static uint16_t s_color = 0u;

uint16_t tft_ayuda_ancho_barra(uint32_t ms)
{
  if (ms >= UI_PULSACION_MUY_LARGA_MS)
    return TFT_AYUDA_BARRA_W;
  return (uint16_t)((ms * TFT_AYUDA_BARRA_W) / UI_PULSACION_MUY_LARGA_MS);
}

static uint16_t color_barra(uint32_t ms)
{
  if (ms >= UI_PULSACION_MUY_LARGA_MS)
    return TFT_COLOR_ALARMA;
  if (ms >= UI_PULSACION_LARGA_MS)
    return TFT_COLOR_AVISO;
  return TFT_COLOR_ROTULO;
}

void tft_ayuda_tiempo(ili9341_t *lcd, uint32_t ms)
{
  if (NULL == lcd)
    return;
  uint16_t ancho = tft_ayuda_ancho_barra(ms);
  uint16_t color = color_barra(ms);
  if ((ancho == s_ancho) && ((0u == ancho) || (color == s_color)))
    return;
  if (ancho > 0u)
    ili9341_fill_rect(lcd, color, TFT_AYUDA_BARRA_X, TFT_AYUDA_BARRA_Y, ancho, TFT_AYUDA_BARRA_H);
  if (ancho < TFT_AYUDA_BARRA_W)
    ili9341_fill_rect(lcd, TFT_COLOR_BARRA_VACIA, (int16_t)(TFT_AYUDA_BARRA_X + ancho), TFT_AYUDA_BARRA_Y,
                      (uint16_t)(TFT_AYUDA_BARRA_W - ancho), TFT_AYUDA_BARRA_H);
  ili9341_fill_rect(lcd, TFT_COLOR_BLANCO, (int16_t)MARCA_X, (int16_t)TFT_AYUDA_MARCA_Y, 1, MARCA_ALTO);
  s_ancho = ancho;
  s_color = color;
}

void tft_ayuda_texto(ili9341_t *lcd, const char *texto, uint16_t color)
{
  if ((NULL == lcd) || (NULL == texto))
    return;
  ui_field_set_colors(&s_texto, color, TFT_COLOR_NEGRO);
  ui_field_printf(&s_texto, "%s", texto);
  ui_field_render(lcd, &s_texto);
}

/* separador arriba y el resto en negro (cada pixel se escribe una vez) */
static void zona(ili9341_t *lcd)
{
  ili9341_fill_rect(lcd, TFT_COLOR_LINEA, 0, (int16_t)TFT_AYUDA_Y, 240, 1);
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, (int16_t)(TFT_AYUDA_Y + 1u), 240, (uint16_t)(TFT_AYUDA_ALTO - 1u));
}

void tft_ayuda_vacia(ili9341_t *lcd)
{
  if (NULL == lcd)
    return;
  zona(lcd);
  s_ancho = 0xFFFFu;
}

void tft_ayuda_dibujar(ili9341_t *lcd, const char *texto, uint16_t color)
{
  if (NULL == lcd)
    return;
  zona(lcd);
  ui_field_init(&s_texto, TFT_AYUDA_TEXTO_X, TFT_AYUDA_TEXTO_Y, TFT_AYUDA_LARGO, &ili9341_font_7x10,
                color, TFT_COLOR_NEGRO);
  tft_ayuda_texto(lcd, (NULL != texto) ? texto : "", color);
  s_ancho = 0xFFFFu;
  tft_ayuda_tiempo(lcd, 0u);
}
