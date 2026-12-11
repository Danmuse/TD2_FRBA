/*
 * tft_ui.c
 *
 * Implementacion de los campos con redibujado parcial.
 * Ver tft_ui.h para el diseno y las reglas de uso.
 */

#include "tft_ui.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

void ui_field_init(ui_field_t *f, uint16_t x, uint16_t y, uint8_t len,
                   const ili9341_font_t *font,
                   ili9341_color_t fg, ili9341_color_t bg)
{
  if (NULL == f)
    return;

  if (len > UI_FIELD_MAX_LEN)
    len = UI_FIELD_MAX_LEN;
  if (0u == len)
    len = 1u;

  f->x      = x;
  f->y      = y;
  f->font   = font;
  f->fg     = fg;
  f->bg     = bg;
  f->capas  = NULL;
  f->escala = 1u;
  f->len    = len;

  memset(f->shown,  ' ', len);
  memset(f->wanted, ' ', len);
  f->shown[len]  = '\0';
  f->wanted[len] = '\0';

  /* El primer render pinta las len celdas: deja el area del campo
   * establecida (fondo). */
  f->force = true;
}

void ui_field_printf(ui_field_t *f, const char *fmt, ...)
{
  char tmp[UI_FIELD_MAX_LEN + 1u];
  int  n;

  if ((NULL == f) || (NULL == fmt))
    return;

  va_list ap;
  va_start(ap, fmt);
  n = vsnprintf(tmp, sizeof tmp, fmt, ap);
  va_end(ap);

  if ((n < 0) || ((unsigned)n > (unsigned)f->len)) {
    /* Error de formato o texto que no entra: nunca mostrar un numero
     * recortado. Campo lleno de '#' = error evidente. */
    memset(f->wanted, '#', f->len);
  } else {
    memcpy(f->wanted, tmp, (size_t)n);
    /* Relleno con espacios a la derecha hasta el ancho fijo: pisa
     * cualquier resto de un valor anterior mas largo. */
    memset(&f->wanted[n], ' ', (size_t)(f->len - (uint8_t)n));
  }
  f->wanted[f->len] = '\0';
}

void ui_field_invalidate(ui_field_t *f)
{
  if (NULL == f)
    return;
  f->force = true;
}

void ui_field_render(ili9341_t *lcd, ui_field_t *f)
{
  if ((NULL == lcd) || (NULL == f) || (NULL == f->font))
    return;

  const bool directo = (NULL == f->capas) && (1u == f->escala);
  const uint16_t paso = (uint16_t)(f->font->width * f->escala);

  /* Fondo liso para las celdas escaladas sin imagen */
  const tft_capas_t liso = { .color = f->bg, .n = 0u };
  const tft_capas_t *fondo = (NULL != f->capas) ? f->capas : &liso;

  ili9341_text_attr_t attr = {
    .font     = f->font,
    .fg_color = f->fg,
    .bg_color = f->bg,
    .origin_y = f->y
  };

  for (uint8_t i = 0u; i < f->len; ++i) {
    if (f->force || (f->wanted[i] != f->shown[i])) {
      uint16_t x = (uint16_t)(f->x + (uint16_t)i * paso);
      if (directo) {
        attr.origin_x = x;
        ili9341_draw_char(lcd, attr, f->wanted[i]);
      } else {
        (void)tft_capas_caracter(lcd, fondo, f->font, f->escala, f->fg,
                                 (int16_t)x, (int16_t)f->y, f->wanted[i]);
      }
      f->shown[i] = f->wanted[i];
    }
  }
  f->force = false;
}

void ui_field_set_colors(ui_field_t *f, ili9341_color_t fg, ili9341_color_t bg)
{
  if (NULL == f)
    return;
  if ((f->fg != fg) || (f->bg != bg)) {
    f->fg    = fg;
    f->bg    = bg;
    f->force = true;
  }
}

void ui_field_set_capas(ui_field_t *f, const tft_capas_t *capas)
{
  if (NULL == f)
    return;
  if (f->capas != capas) {
    f->capas = capas;
    f->force = true;
  }
}

void ui_field_set_escala(ui_field_t *f, uint8_t escala)
{
  if (NULL == f)
    return;
  if (2u != escala)
    escala = 1u;
  if (f->escala != escala) {
    f->escala = escala;
    f->force  = true;
  }
}

uint16_t ui_field_ancho_px(const ui_field_t *f)
{
  if ((NULL == f) || (NULL == f->font))
    return 0u;
  return (uint16_t)(f->len * f->font->width * f->escala);
}

void ui_texto(ili9341_t *lcd, uint16_t x, uint16_t y, const ili9341_font_t *font,
              ili9341_color_t fg, ili9341_color_t bg, const char *txt)
{
  if ((NULL == lcd) || (NULL == font) || (NULL == txt))
    return;
  ili9341_text_attr_t attr = {
    .font = font, .fg_color = fg, .bg_color = bg, .origin_x = x, .origin_y = y
  };
  for (; '\0' != *txt; ++txt) {
    ili9341_draw_char(lcd, attr, *txt);
    attr.origin_x = (uint16_t)(attr.origin_x + font->width);
  }
}

void ui_texto_capas(ili9341_t *lcd, uint16_t x, uint16_t y, const ili9341_font_t *font,
                    ili9341_color_t fg, const tft_capas_t *capas, const char *txt)
{
  if ((NULL == lcd) || (NULL == font) || (NULL == capas) || (NULL == txt))
    return;
  for (; '\0' != *txt; ++txt) {
    (void)tft_capas_caracter(lcd, capas, font, 1u, fg, (int16_t)x, (int16_t)y, *txt);
    x = (uint16_t)(x + font->width);
  }
}
