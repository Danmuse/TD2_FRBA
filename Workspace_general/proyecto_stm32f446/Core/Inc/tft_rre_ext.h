/*
 * tft_rre_ext.h
 *
 *  Created on: Dec 15, 2026
 *      Author: ddimodica
 */

#ifndef TFT_RRE_EXT_H
#define TFT_RRE_EXT_H

#include <stdbool.h>
#include <stdint.h>
#include <ctype.h>
#include "ili9341.h"
#include "tft_colores.h"

/* Configuracion activa de formatos RRE (identica a RREFont.h del proyecto) */
#define ENABLE_RRE_16B      1
#define ENABLE_RRE_V16B     1
#define ENABLE_RRE_V16B_BG  1

#define RRE_16B             0   /* 16x16, rects (X4Y4W4H4) */
#define RRE_V16B            1   /* 64x32, lines (X6Y5W0H5) */

#define ALIGN_LEFT          0
#define ALIGN_RIGHT        (-1)
#define ALIGN_CENTER       (-2)

/* Geometria y tiempos de animacion (ILI9341.h / processFunctions.cpp) */
#define SCR_WD                        240u
#define SCR_HT                        320u
#define HEIGHT_FLAME_EFFECT           12u
#define MIN_SLOPE_FACTOR_EFFECT       1u
#define MAX_SLOPE_FACTOR_EFFECT       6u
#define FLAME_EFFECT_TRANSITION_TIME  55u

/* Paleta de colores unificada con los textos del header ("PRESS TO TURN ON", "PRESS TO BACK", etc.) */
#define DEFAULT_BACKGROUND_COLOR      TFT_COLOR_NEGRO       /* 0x0000 */
#define BACKGROUND_CHARTS_COLOR       0x0841u               /* Fondo interior oscuro de caja */
#define FRAME_CHARTS_IDLE_COLOR       0x4208u               /* Borde gris oscuro en reposo */
#define FRAME_CHARTS_DISABLED_COLOR   0x2104u               /* Borde tenue cuando esta encendido/bloqueado */
#define FRAME_HOVER_CHARTS_COLOR      TFT_COLOR_FOCO        /* Rojo foco (igual que "PRESS TO BACK" / "PRESS TO TURN ON") */
#define TITLE_HOVER_CHARTS_COLOR      TFT_COLOR_FOCO        /* Titulo en rojo cuando tiene foco */
#define TITLE_CHARTS_IDLE_COLOR       TFT_COLOR_TEXTO       /* Titulo gris claro (igual que "PRESS TO SELECT") */
#define TEXT_CHARTS_ACTIVE_COLOR      TFT_COLOR_VALOR       /* Blanco brillante para valores */
#define TEXT_CHARTS_EDIT_COLOR        TFT_COLOR_PROGRESO    /* Amarillo (igual que "MEASURING...") al editar */
#define TEXT_CHARTS_DISABLED_COLOR    0x7BEFu               /* Gris apagado */
#define LETTER_SPACING_SIZE           1u

typedef struct {
  uint8_t         type;
  uint8_t         wd;
  uint8_t         ht;
  uint8_t         firstCh;
  uint8_t         lastCh;
  const uint8_t  *rects;
  const uint16_t *offs;
} RRE_Font;

typedef struct {
  void           (*fillRectFun)(int x, int y, int w, int h, int c);
  const RRE_Font  *rFont;
  int              scrWd;
  int              scrHt;
  int              spacing;
  int              spacingY;
  int              bold;
  int              sx;
  int              sy;
  int              cr;
  int              fg;
  int              bg;
  uint8_t          minCharWd;
  uint8_t          minDigitWd;
} RREFont_t;

/* Instancias globales equivalentes a g_font y las fuentes de ILI9341.cpp */
extern RREFont_t g_font;
extern const RRE_Font rreInstance_12x16;
extern const RRE_Font rreInstance_Bold13x20v;
extern const uint16_t gradientHr_ILI9341[SCR_WD];

/* Inicializacion y API exacta de RREFont */
void rre_init(RREFont_t *f, ili9341_t *lcd, int swd, int sht);
void rre_set_font(RREFont_t *f, const RRE_Font *fontInstance);
int  rre_char_width(const RREFont_t *f, uint8_t c);
int  rre_draw_char(const RREFont_t *f, int x, int y, unsigned char c);
int  rre_str_width(const RREFont_t *f, const char *str);
int  rre_print_str(const RREFont_t *f, int xpos, int ypos, const char *str);

/* Funciones de ILI9341.cpp */
void drawGradientMenu(ili9341_t *lcd, bool clearBackground, uint8_t topOffset, uint16_t bottomOffset);
void configFont(RREFont_t *font, const RRE_Font *fontInstance, uint16_t color,
                uint8_t scaleX, uint8_t scaleY, uint8_t bold, uint8_t letterSpacing,
                uint8_t minWidth, uint16_t backColor, bool backColorUsage);

/* Funciones de cuadros y valores de processFunctions.cpp */
void ui_draw_chart_box(ili9341_t *lcd, int16_t x, int16_t y, uint16_t w, uint16_t h,
                       const char *label, bool hover, bool idle, bool with_header_gradient);
void ui_display_chart_value(ili9341_t *lcd, int16_t box_x, int16_t box_y, uint16_t box_w, uint16_t box_h,
                            const char *texto, bool es_numero_grande, bool editando, bool idle);

#endif /* TFT_RRE_EXT_H */
