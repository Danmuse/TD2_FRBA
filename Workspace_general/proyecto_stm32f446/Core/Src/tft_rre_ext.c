/*
 * tft_rre_ext.c
 *
 *  Created on: Dec 15, 2026
 *      Author: ddimodica
 */

#include "tft_rre_ext.h"
#include <string.h>
#include "stm32f4xx_hal.h" /* HAL_GetTick() */
#include "pitches.h"
#include "ili9341_gfx.h"   /* ili9341_fill_rect, ili9341_draw_pixel */

RREFont_t g_font;
static ili9341_t *s_rre_lcd = NULL;

/* Callback equivalente a customRect() en ILI9341.cpp */
static void stm32_custom_rect(int x, int y, int w, int h, int c)
{
  if ((NULL == s_rre_lcd) || (w <= 0) || (h <= 0)) {
    return;
  }
  ili9341_fill_rect(s_rre_lcd, (uint16_t)c, (int16_t)x, (int16_t)y, (uint16_t)w, (uint16_t)h);
}

static bool rre_is_number(uint8_t ch)
{
  return isdigit(ch) || (ch == ' ') || (ch == '-');
}

const RRE_Font rreInstance_12x16 = {
  RRE_16B, 11, 16, 0x20, 0x7f,
  (const uint8_t *)font12x16_RectsInstance,
  (const uint16_t *)font12x16_CharOffsInstance
};

const RRE_Font rreInstance_Bold13x20v = {
  RRE_V16B, 13, 20, 0x20, 0x3a,
  (const uint8_t *)fontBold13x20v_RectsInstance,
  (const uint16_t *)fontBold13x20v_CharOffsInstance
};

void rre_init(RREFont_t *f, ili9341_t *lcd, int swd, int sht)
{
  if (NULL == f) {
    return;
  }
  s_rre_lcd      = lcd;
  f->fillRectFun = stm32_custom_rect;
  f->rFont       = NULL;
  f->scrWd       = swd;
  f->scrHt       = sht;
  f->cr          = 0;
  f->bold        = 0;
  f->sx          = 1;
  f->sy          = 1;
  f->fg          = 1;
  f->bg          = 1;
  f->spacing     = 1;
  f->spacingY    = 0;
  f->minCharWd   = 0;
  f->minDigitWd  = 0;
}

void rre_set_font(RREFont_t *f, const RRE_Font *fontInstance)
{
  if (NULL == f) {
    return;
  }
  f->rFont      = fontInstance;
  f->minCharWd  = 0u;
  f->minDigitWd = 0u;
  f->spacing    = 1;
  f->spacingY   = 0;
}

/* Traduccion directa de RREFont::charWidthOptim() sin pgm_read_word */
static int rre_char_width_optim(const RREFont_t *f, uint8_t c)
{
  const RRE_Font *rf = f->rFont;
  if ((NULL == rf) || (c < rf->firstCh) || (c > rf->lastCh)) {
    return (c == ' ') ? (rf ? (rf->wd / 2) : 0) : 0;
  }
  uint16_t recIdx = rf->offs[c - rf->firstCh];
  uint16_t recNum = (uint16_t)(rf->offs[c - rf->firstCh + 1u] - recIdx);
  if (0u == recNum) {
    return rf->wd / 2;
  }

  int chWd    = rf->wd;
  int lastIdx = (int)(recNum - 1u + recIdx);
  const uint16_t *rects = (const uint16_t *)rf->rects;

  switch (rf->type & 0x0Fu) {
#if ENABLE_RRE_16B == 1
    case RRE_16B: {
      uint16_t v = rects[lastIdx];
      chWd = (v & 0x000Fu) + 1 + ((v & 0x0F00u) >> 8);
      break;
    }
#endif
#if ENABLE_RRE_V16B == 1
    case RRE_V16B: {
      uint16_t v = rects[lastIdx];
      chWd = (v & 0x003Fu) + 1;
      break;
    }
#endif
    default:
      break;
  }
  return chWd;
}

int rre_char_width(const RREFont_t *f, uint8_t c)
{
  if ((NULL == f) || (NULL == f->rFont)) {
    return 0;
  }
  int wd  = rre_char_width_optim(f, c);
  int wdL = 0;
  int wdR = f->spacing;

  if (rre_is_number(c) && (f->minDigitWd > 0u)) {
    if ((int)f->minDigitWd > wd) {
      wdL  = ((int)f->minDigitWd - wd) / 2;
      wdR += ((int)f->minDigitWd - wd - wdL);
    }
  } else if ((int)f->minCharWd > wd) {
    wdL  = ((int)f->minCharWd - wd) / 2;
    wdR += ((int)f->minCharWd - wd - wdL);
  }
  return (wd + wdL + wdR + f->bold) * f->sx;
}

/* Traduccion directa de RREFont::drawChar() con soporte sin parpadeo RRE_16B y RRE_V16B_BG */
int rre_draw_char(const RREFont_t *f, int x, int y, unsigned char c)
{
  if ((NULL == f) || (NULL == f->rFont) || (NULL == f->fillRectFun)) {
    return 0;
  }
  const RRE_Font *rf = f->rFont;
  if ((x >= f->scrWd) || (y >= f->scrHt) || ((x + rf->wd * f->sx - 1) < 0) || ((y + rf->ht * f->sy - 1) < 0)) {
    return 0;
  }
  if ((c < rf->firstCh) || (c > rf->lastCh)) {
    return rre_char_width(f, c);
  }

  uint16_t recIdx = rf->offs[c - rf->firstCh];
  uint16_t recNum = (uint16_t)(rf->offs[c - rf->firstCh + 1u] - recIdx);
  int chWd = rre_char_width_optim(f, c);
  int wd   = chWd;
  int wdL  = 0;
  int wdR  = f->spacing;

  if (rre_is_number(c) && (f->minDigitWd > 0u)) {
    if ((int)f->minDigitWd > wd) {
      wdL  = ((int)f->minDigitWd - wd) / 2;
      wdR += ((int)f->minDigitWd - wd - wdL);
    }
  } else if ((int)f->minCharWd > wd) {
    wdL  = ((int)f->minCharWd - wd) / 2;
    wdR += ((int)f->minCharWd - wd - wdL);
  }

  if ((x + wd + wdL + wdR) > f->scrWd) wdR = ((f->scrWd - x - wdL - wd) > 0) ? (f->scrWd - x - wdL - wd) : 0;
  if ((x + wd + wdL + wdR) > f->scrWd) wd  = ((f->scrWd - x - wdL) > 0) ? (f->scrWd - x - wdL) : 0;
  if ((x + wd + wdL + wdR) > f->scrWd) wdL = ((f->scrWd - x) > 0) ? (f->scrWd - x) : 0;
  wd += wdR + wdL;

  int type = rf->type & 0x0Fu;
#if ENABLE_RRE_V16B_BG == 1
  if ((f->bg != f->fg) && ((0u == recNum) || (type == RRE_16B))) {
    f->fillRectFun(x, y, (wd + f->bold) * f->sx, rf->ht * f->sy, f->bg);
  }
#else
  if (f->bg != f->fg) {
    f->fillRectFun(x, y, (wd + f->bold) * f->sx, rf->ht * f->sy, f->bg);
  }
#endif

  x += wdL * f->sx;
  if (0u == recNum) {
    return (wd + f->bold) * f->sx;
  }

  const uint16_t *rects = (const uint16_t *)rf->rects;

  switch (type) {
#if ENABLE_RRE_16B == 1
    case RRE_16B:
      for (uint16_t i = 0u; i < recNum; i++) {
        uint16_t v  = rects[i + recIdx];
        int xf = (v & 0x000Fu);
        int yf = (v & 0x00F0u) >> 4;
        int wf = ((v & 0x0F00u) >> 8) + 1;
        int hf = ((v & 0xF000u) >> 12) + 1;
        f->fillRectFun(x + xf * f->sx, y + yf * f->sy, f->bold + wf * f->sx, hf * f->sy, f->fg);
      }
      break;
#endif
#if ENABLE_RRE_V16B == 1
    case RRE_V16B:
#if ENABLE_RRE_V16B_BG == 1
      if (f->bg != f->fg) {
        if (wdL > 0) {
          f->fillRectFun(x - wdL * f->sx, y, wdL * f->sx, rf->ht * f->sy, f->bg);
        }
        const uint16_t *crects = rects + recIdx;
        uint16_t idx = 0u;
        while (idx < recNum) {
          uint16_t v   = crects[idx];
          int xf       = (v & 0x003Fu);
          int ybg      = 0;
          int xfCur    = xf;
          while ((xf == xfCur) && (idx < recNum)) {
            v = crects[idx];
            int yf = (v >> 6) & 0x001Fu;
            int hf = ((v >> 11) & 0x001Fu) + 1;
            if (yf > ybg) {
              f->fillRectFun(x + xfCur * f->sx, y + ybg * f->sy, f->sx, (yf - ybg) * f->sy, f->bg);
            }
            ybg = yf + hf;
            f->fillRectFun(x + xfCur * f->sx, y + yf * f->sy, f->bold + f->sx, hf * f->sy, f->fg);
            idx++;
            if (idx < recNum) {
              xf = (crects[idx] & 0x003Fu);
            }
          }
          if (ybg < rf->ht) {
            f->fillRectFun(x + xfCur * f->sx, y + ybg * f->sy, f->bold + f->sx, (rf->ht - ybg) * f->sy, f->bg);
          }
        }
        if (wdR > 0) {
          f->fillRectFun(x + chWd * f->sx, y, wdR * f->sx, rf->ht * f->sy, f->bg);
        }
      } else
#endif
      {
        for (uint16_t i = 0u; i < recNum; i++) {
          uint16_t v = rects[i + recIdx];
          int xf = (v & 0x003Fu);
          int yf = (v >> 6) & 0x001Fu;
          int hf = ((v >> 11) & 0x001Fu) + 1;
          f->fillRectFun(x + xf * f->sx, y + yf * f->sy, f->bold + f->sx, hf * f->sy, f->fg);
        }
      }
      break;
#endif
    default:
      break;
  }
  return (wd + f->bold) * f->sx;
}

int rre_str_width(const RREFont_t *f, const char *str)
{
  if ((NULL == f) || (NULL == str)) {
    return 0;
  }
  int wd = 0;
  while (*str) {
    wd += rre_char_width(f, (uint8_t)(*str++));
  }
  return wd;
}

int rre_print_str(const RREFont_t *f, int xpos, int ypos, const char *str)
{
  if ((NULL == f) || (NULL == f->rFont) || (NULL == str)) {
    return xpos;
  }
  int x  = xpos;
  int y  = ypos;
  int wd = rre_str_width(f, str);

  if (x == ALIGN_RIGHT) {
    x = f->scrWd - wd;
  } else if (x < 0) {
    x = (f->scrWd - wd) / 2;
  }
  if (x < 0) {
    x = 0;
  }

  while (*str) {
    unsigned char ch = (unsigned char)(*str++);
    int cwd = rre_char_width(f, ch);
    if ((ch == 10u) || (f->cr && ((x + cwd) >= f->scrWd))) {
      x  = xpos;
      y += f->rFont->ht * f->sy + f->spacingY;
      if (ch == 10u) {
        continue;
      }
    }
    rre_draw_char(f, x, y, ch);
    x += cwd;
  }
  return x;
}

/* configFont() identico a ILI9341.cpp */
void configFont(RREFont_t *font, const RRE_Font *fontInstance, uint16_t color,
                uint8_t scaleX, uint8_t scaleY, uint8_t bold, uint8_t letterSpacing,
                uint8_t minWidth, uint16_t backColor, bool backColorUsage)
{
  if ((NULL == font) || (NULL == fontInstance)) {
    return;
  }
  rre_set_font(font, fontInstance);
  if (backColorUsage) {
    font->fg = color;
    font->bg = backColor;
  } else {
    font->fg = color;
    font->bg = color;
  }
  font->sx      = (scaleX == 0u) ? 1 : (int)scaleX;
  font->sy      = (scaleY == 0u) ? 1 : (int)scaleY;
  font->bold    = (int)bold;
  font->spacing = (int)letterSpacing;

  if (fontInstance->type == RRE_16B) {
    font->minCharWd = (minWidth < 6u) ? 6u : minWidth;
  } else if (fontInstance->type == RRE_V16B) {
    font->minDigitWd = (minWidth < 7u) ? 7u : minWidth;
  }
}

/* Helper interno para drawGradientMenu */
static void draw_gradient_hline(ili9341_t *lcd, int16_t y, const uint16_t *line)
{
  uint16_t x = 0u;
  while (x < SCR_WD) {
    uint16_t color = line[x];
    uint16_t run = 1u;
    while (((x + run) < SCR_WD) && (line[x + run] == color)) {
      run++;
    }
    ili9341_fill_rect(lcd, color, (int16_t)x, y, run, 1u);
    x = (uint16_t)(x + run);
  }
}

/* drawGradientMenu() identico a ILI9341.cpp */
void drawGradientMenu(ili9341_t *lcd, bool clearBackground, uint8_t topOffset, uint16_t bottomOffset)
{
  static uint8_t  slopeDinamicFactor   = MIN_SLOPE_FACTOR_EFFECT;
  static bool     incrementSlopeFactor = true;
  static uint32_t flameEffectMillis    = 0u;
  uint16_t gradientInstance[SCR_WD];

  if ((NULL == lcd) || (bottomOffset <= (uint16_t)(topOffset + 2u * HEIGHT_FLAME_EFFECT))) {
    return;
  }

  uint32_t now = HAL_GetTick();
  if (clearBackground) {
    flameEffectMillis = now;
    ili9341_fill_rect(lcd, DEFAULT_BACKGROUND_COLOR, 0, (int16_t)topOffset,
                      SCR_WD, (uint16_t)(bottomOffset - topOffset));
    slopeDinamicFactor = MIN_SLOPE_FACTOR_EFFECT;
  } else if ((now - flameEffectMillis) > FLAME_EFFECT_TRANSITION_TIME) {
    flameEffectMillis = now;
    if (slopeDinamicFactor >= MAX_SLOPE_FACTOR_EFFECT) {
      incrementSlopeFactor = false;
    } else if (slopeDinamicFactor <= MIN_SLOPE_FACTOR_EFFECT) {
      incrementSlopeFactor = true;
    }
    slopeDinamicFactor = incrementSlopeFactor ? (uint8_t)(slopeDinamicFactor + 1u)
                                              : (uint8_t)(slopeDinamicFactor - 1u);
  } else {
    return;
  }

  for (uint16_t idx = 0u; idx < SCR_WD; idx++) {
    gradientInstance[idx] = gradientHr_ILI9341[idx];
  }

  for (uint8_t lineTFT = 0u; lineTFT < HEIGHT_FLAME_EFFECT; lineTFT++) {
    for (uint8_t slopeFactor = 0u; slopeFactor < slopeDinamicFactor; slopeFactor++) {
      for (uint16_t idx = 0u; idx < (SCR_WD / 2u); idx++) {
        gradientInstance[(SCR_WD / 2u) - 1u + idx] = gradientInstance[(SCR_WD / 2u) - 1u + idx + 1u];
        gradientInstance[(SCR_WD / 2u) - idx]      = gradientInstance[(SCR_WD / 2u) - idx - 1u];
        if (idx != ((SCR_WD / 2u) - 1u)) {
          gradientInstance[(SCR_WD / 2u) - idx - 1u] = DEFAULT_BACKGROUND_COLOR;
        }
      }
    }
    draw_gradient_hline(lcd, (int16_t)(topOffset + lineTFT), gradientInstance);
    draw_gradient_hline(lcd, (int16_t)(bottomOffset - lineTFT - 1u), gradientInstance);
  }
}

/* Helper para marcos redondeados de 1 px (signal_drawCharts) */
static void draw_round_rect_1px(ili9341_t *lcd, int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t r, uint16_t color)
{
  if ((w < (2u * r)) || (h < (2u * r))) {
    return;
  }
  ili9341_fill_rect(lcd, color, (int16_t)(x + r), y, (uint16_t)(w - 2u * r), 1u);
  ili9341_fill_rect(lcd, color, (int16_t)(x + r), (int16_t)(y + h - 1u), (uint16_t)(w - 2u * r), 1u);
  ili9341_fill_rect(lcd, color, x, (int16_t)(y + r), 1u, (uint16_t)(h - 2u * r));
  ili9341_fill_rect(lcd, color, (int16_t)(x + w - 1u), (int16_t)(y + r), 1u, (uint16_t)(h - 2u * r));

  int16_t f = (int16_t)(1 - (int16_t)r), ddF_x = 1, ddF_y = (int16_t)(-2 * (int16_t)r);
  int16_t cx = 0, cy = (int16_t)r;
  while (cx < cy) {
    if (f >= 0) { cy--; ddF_y += 2; f += ddF_y; }
    cx++; ddF_x += 2; f += ddF_x;
    int16_t xl = (int16_t)(x + r), xr = (int16_t)(x + w - 1u - r);
    int16_t yt = (int16_t)(y + r), yb = (int16_t)(y + h - 1u - r);
    ili9341_draw_pixel(lcd, color, (int16_t)(xr + cx), (int16_t)(yt - cy));
    ili9341_draw_pixel(lcd, color, (int16_t)(xr + cy), (int16_t)(yt - cx));
    ili9341_draw_pixel(lcd, color, (int16_t)(xl - cx), (int16_t)(yt - cy));
    ili9341_draw_pixel(lcd, color, (int16_t)(xl - cy), (int16_t)(yt - cx));
    ili9341_draw_pixel(lcd, color, (int16_t)(xr + cx), (int16_t)(yb + cy));
    ili9341_draw_pixel(lcd, color, (int16_t)(xr + cy), (int16_t)(yb + cx));
    ili9341_draw_pixel(lcd, color, (int16_t)(xl - cx), (int16_t)(yb + cy));
    ili9341_draw_pixel(lcd, color, (int16_t)(xl - cy), (int16_t)(yb + cx));
  }
}

void ui_draw_chart_box(ili9341_t *lcd, int16_t x, int16_t y, uint16_t w, uint16_t h,
                       const char *label, bool hover, bool idle, bool with_header_gradient)
{
  if ((NULL == lcd) || (h <= 16u) || (w <= 12u)) {
    return;
  }
  uint16_t frame_color = hover ? FRAME_HOVER_CHARTS_COLOR
                               : (idle ? FRAME_CHARTS_IDLE_COLOR : FRAME_CHARTS_DISABLED_COLOR);
  uint16_t title_color = hover ? TITLE_HOVER_CHARTS_COLOR
                               : (idle ? TITLE_CHARTS_IDLE_COLOR : TEXT_CHARTS_DISABLED_COLOR);

  draw_round_rect_1px(lcd, (int16_t)(x + 0), (int16_t)(y + 10), (uint16_t)(w - 0u), (uint16_t)(h - 10u), 10u, frame_color);
  draw_round_rect_1px(lcd, (int16_t)(x + 1), (int16_t)(y + 11), (uint16_t)(w - 2u), (uint16_t)(h - 12u), 10u, frame_color);
  draw_round_rect_1px(lcd, (int16_t)(x + 2), (int16_t)(y + 12), (uint16_t)(w - 4u), (uint16_t)(h - 14u), 10u, frame_color);
  ili9341_fill_rect(lcd, BACKGROUND_CHARTS_COLOR, (int16_t)(x + 3), (int16_t)(y + 13),
                    (uint16_t)(w - 6u), (uint16_t)(h - 16u));

  if (with_header_gradient) {
    drawGradientMenu(lcd, false, (uint8_t)(y + 13), (uint16_t)(y + h - 3u));
  }

  if ((NULL != label) && (label[0] != '\0')) {
    configFont(&g_font, &rreInstance_12x16, title_color,
               1u, 1u, 1u, LETTER_SPACING_SIZE, 6u, DEFAULT_BACKGROUND_COLOR, true);
    int tx = x + ((int)w - rre_str_width(&g_font, label)) / 2;
    int ty = y + 10 - (g_font.rFont->ht / 2) - (int)LETTER_SPACING_SIZE;
    rre_print_str(&g_font, tx, ty, label);
  }
}

void ui_display_chart_value(ili9341_t *lcd, int16_t box_x, int16_t box_y, uint16_t box_w, uint16_t box_h,
                            const char *texto, bool es_numero_grande, bool editando, bool idle)
{
  if ((NULL == lcd) || (NULL == texto)) {
    return;
  }
  uint16_t fg = editando ? TEXT_CHARTS_EDIT_COLOR
                         : (idle ? TEXT_CHARTS_ACTIVE_COLOR : TEXT_CHARTS_DISABLED_COLOR);

  ili9341_fill_rect(lcd, BACKGROUND_CHARTS_COLOR,
                    (int16_t)(box_x + 5), (int16_t)(box_y + 19),
                    (uint16_t)(box_w - 10u), (uint16_t)(box_h - 24u));

  if (es_numero_grande) {
    configFont(&g_font, &rreInstance_Bold13x20v, fg,
               1u, 1u, 1u, LETTER_SPACING_SIZE, 16u, BACKGROUND_CHARTS_COLOR, true);
  } else {
    configFont(&g_font, &rreInstance_12x16, fg,
               1u, 2u, 2u, LETTER_SPACING_SIZE, 13u, BACKGROUND_CHARTS_COLOR, true);
  }

  int tx = box_x + ((int)box_w - rre_str_width(&g_font, texto)) / 2;
  int ty = box_y + 10 + ((int)(box_h - 10u) - (g_font.rFont->ht * g_font.sy)) / 2;
  rre_print_str(&g_font, tx, ty, texto);
}
