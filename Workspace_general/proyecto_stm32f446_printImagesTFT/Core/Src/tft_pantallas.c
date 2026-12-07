/*
 * tft_pantallas.c
 *
 * Implementacion de la pantalla de prueba del display.
 * Ver tft_pantallas.h para el uso.
 *
 * Geometria (portrait 240x320):
 *   y   8..25   titulo (11x18), 18 caracteres = 198 px, x 21
 *   y  32       linea separadora
 *   y  42..59   rotulo "Segundos" (11x18)
 *   y  64..73   descriptor (7x10)
 *   y  82..107  segundos: campo de 7 caracteres 16x26 = 112 px, x 64
 *   y 118       linea separadora
 *   y 126..143  rotulo "SW_ENC (PC13)" (11x18)
 *   y 148..157  descriptor (7x10)
 *   y 166..191  nivel: campo de 1 caracter 16x26, x 112
 *   y 202       linea separadora
 *   y 266..317  pie: 4 lineas 7x10, paso 14 px (max 33 caracteres)
 *
 * El campo de segundos tiene 7 caracteres: HAL_GetTick() es de 32 bits y
 * vuelve a 0 a los 49,7 dias, asi que tick/1000 nunca pasa de 4294967
 * (7 digitos) y el campo nunca desborda.
 *
 * Nota sobre acentos: las fuentes del driver solo tienen ASCII 0x20..0x7E,
 * por eso todos los textos van sin tildes ni enie.
 */

#include "tft_pantallas.h"

#include "ili9341_gfx.h"
#include "ili9341_font.h"
#include "tft_ui.h"

/* ------------------------------------------------------------------ */
/* Geometria                                                           */
/* ------------------------------------------------------------------ */

#define SEG_LEN      7u     /* caracteres del campo de segundos         */
#define SEG_X        64u    /* (240 - 7 * 16) / 2                       */
#define SEG_Y        82u

#define SW_X         112u   /* (240 - 16) / 2                           */
#define SW_Y         166u

#define TEMP_LEN     6u     /* caracteres del campo de segundos         */
#define TEMP_X       (240 - TEMP_LEN * 16) / 2
#define TEMP_Y       82u

#define ENC_POS_LEN  7u     /* caracteres del campo de segundos         */
#define ENC_POS_X    (240 - ENC_POS_LEN * 16) / 2
#define ENC_POS_Y    166u

#define PIE_Y0       266u
#define PIE_PASO_Y   14u

/* ------------------------------------------------------------------ */
/* Estado del modulo                                                   */
/* ------------------------------------------------------------------ */

static ili9341_t *s_lcd = NULL;

static ui_field_t f_segundos;
static ui_field_t f_sw_enc;

static ui_field_t f_temp;
static ui_field_t f_enc_pos;

/* ------------------------------------------------------------------ */
/* Ayudantes                                                           */
/* ------------------------------------------------------------------ */

static void rotulo(const ili9341_font_t *font, ili9341_color_t color,
                   uint16_t x, uint16_t y, const char *txt)
{
  ili9341_text_attr_t a = {
    .font = font, .fg_color = color, .bg_color = ILI9341_BLACK,
    .origin_x = x, .origin_y = y
  };
  ili9341_draw_string(s_lcd, a, (char *)txt);
}

/* ------------------------------------------------------------------ */
/* Layout estatico (se dibuja UNA vez)                                 */
/* ------------------------------------------------------------------ */

static void layout(void)
{
  static const char *const k_pie[] = {
    "Segundos: tiempo desde el reset",
    "SW_ENC: nivel crudo del pin PC13",
    "Nucleo (B1): 1 suelto, 0 apretado",
    "Placa: 1 apretado, 0 suelto",
  };

  ili9341_fill_screen(s_lcd, ILI9341_BLACK);

  rotulo(&ili9341_font_11x18, ILI9341_WHITE, 21, 8, "Prueba del display");
  ili9341_draw_line(s_lcd, ILI9341_DARKGREY, 0, 32, 239, 32);

  rotulo(&ili9341_font_11x18, ILI9341_LIGHTGREY, 4, 42, "Segundos");
  rotulo(&ili9341_font_7x10,  ILI9341_DARKGREY,  4, 64, "desde el arranque");
  ui_field_init(&f_segundos, SEG_X, SEG_Y, SEG_LEN, &ili9341_font_16x26,
                ILI9341_GREEN, ILI9341_BLACK);

  ili9341_draw_line(s_lcd, ILI9341_DARKGREY, 0, 118, 239, 118);

  rotulo(&ili9341_font_11x18, ILI9341_LIGHTGREY, 4, 126, "SW_ENC (PC13)");
  rotulo(&ili9341_font_7x10,  ILI9341_DARKGREY,  4, 148, "nivel crudo 0/1");
  ui_field_init(&f_sw_enc, SW_X, SW_Y, 1, &ili9341_font_16x26,
                ILI9341_DARKGREY, ILI9341_BLACK);

  ili9341_draw_line(s_lcd, ILI9341_DARKGREY, 0, 202, 239, 202);

  for (uint8_t i = 0u; i < (uint8_t)(sizeof k_pie / sizeof k_pie[0]); ++i) {
    rotulo(&ili9341_font_7x10, ILI9341_DARKGREY, 4,
           (uint16_t)(PIE_Y0 + i * PIE_PASO_Y), k_pie[i]);
  }
}


static void layout_stats(void)
{
  /*
  static const char *const k_pie[] = {
    "Segundos: tiempo desde el reset",
    "SW_ENC: nivel crudo del pin PC13",
    "Nucleo (B1): 1 suelto, 0 apretado",
    "Placa: 1 apretado, 0 suelto",
  };*/

  ili9341_fill_screen(s_lcd, ILI9341_BLACK);

  rotulo(&ili9341_font_11x18, ILI9341_WHITE, 21, 8, "Prueba del display");
  ili9341_draw_line(s_lcd, ILI9341_DARKGREY, 0, 32, 239, 32);

  rotulo(&ili9341_font_11x18, ILI9341_LIGHTGREY, 4, 42, "Temperature [Celsius]");
  rotulo(&ili9341_font_7x10,  ILI9341_DARKGREY,  4, 64, "Symmetrical source");
  ui_field_init(&f_temp, TEMP_X, TEMP_Y, TEMP_LEN, &ili9341_font_16x26, ILI9341_GREEN, ILI9341_BLACK);

  ili9341_draw_line(s_lcd, ILI9341_DARKGREY, 0, 118, 239, 118);

  rotulo(&ili9341_font_11x18, ILI9341_LIGHTGREY, 4, 126, "Encoder position");
  // rotulo(&ili9341_font_7x10,  ILI9341_DARKGREY,  4, 148, "");
  ui_field_init(&f_enc_pos, ENC_POS_X, ENC_POS_Y, ENC_POS_LEN, &ili9341_font_16x26, ILI9341_GREEN, ILI9341_BLACK);

  ili9341_draw_line(s_lcd, ILI9341_DARKGREY, 0, 202, 239, 202);
  /*
  for (uint8_t i = 0u; i < (uint8_t)(sizeof k_pie / sizeof k_pie[0]); ++i) {
    rotulo(&ili9341_font_7x10, ILI9341_DARKGREY, 4,
           (uint16_t)(PIE_Y0 + i * PIE_PASO_Y), k_pie[i]);
  }*/
}

/* ------------------------------------------------------------------ */
/* API                                                                 */
/* ------------------------------------------------------------------ */

void pantallas_init(ili9341_t *lcd)
{
  if (NULL == lcd)
    return;
  s_lcd = lcd;
  layout();
}

void pantallas_init_stats(ili9341_t *lcd)
{
  if (NULL == lcd)
	return;
  s_lcd = lcd;
  layout_stats();
}

void pantallas_tick(const pantalla_datos_t *d)
{
  if ((NULL == s_lcd) || (NULL == d))
    return;

  ui_field_printf(&f_segundos, "%7lu", (unsigned long)d->segundos);
  ui_field_render(s_lcd, &f_segundos);

  bool alto = (0u != d->sw_enc);

  /* 1 en verde, 0 en gris: el cambio de color fuerza el repintado */
  ui_field_set_colors(&f_sw_enc, alto ? ILI9341_GREEN : ILI9341_DARKGREY,
                      ILI9341_BLACK);
  ui_field_printf(&f_sw_enc, "%c", alto ? '1' : '0');
  ui_field_render(s_lcd, &f_sw_enc);
}

void pantallas_stats(const pantalla_stats_t *d)
{
  if ((NULL == s_lcd) || (NULL == d))
    return;

  int32_t centesimas = (int32_t)(d->temp * 100.0f + (d->temp >= 0.0f ? 0.5f : -0.5f));
  int32_t ent = centesimas / 100;
  int32_t dec = centesimas % 100;
  if (dec < 0) dec = -dec;

  ui_field_printf(&f_temp, "%3ld.%02ld", (signed long)ent, (signed long)dec);
  ui_field_render(s_lcd, &f_temp);

  // ui_field_set_colors(&f_enc_pos, ILI9341_GREEN, ILI9341_DARKGREY);
  ui_field_printf(&f_enc_pos, "%7ld", (signed long)d->enc_pos);
  ui_field_render(s_lcd, &f_enc_pos);

  /* 1 en verde, 0 en gris: el cambio de color fuerza el repintado */
  //ui_field_set_colors(&f_temp, alto ? ILI9341_GREEN : ILI9341_DARKGREY, ILI9341_BLACK);
  //ui_field_printf(&f_temp, "%c", alto ? '1' : '0');
  //ui_field_render(s_lcd, &f_temp);
}
