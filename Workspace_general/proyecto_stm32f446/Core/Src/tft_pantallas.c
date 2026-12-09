/*
 * tft_pantallas.c
 *
 * Splash, menu e ilustraciones (ver tft_pantallas.h).
 *
 * Geometria (portrait 240x320; C = TFT_CONTENIDO_Y, 50 con la ayuda de
 * 30 px):
 *   splash        imagen 240x240 en (0,40); bandas negras arriba y abajo
 *   menu          capas en (0,C) 240x240: fondo opaco + marco (mezcla)
 *                 de 234x141 en (3,C+49), centrado; interior del marco
 *                 x 24..215, y C+68..C+165
 *                 opciones 11x18: y C+77, C+107, C+137
 *   ilustracion   imagen 200x200 en (20,C+20); negro alrededor hasta y=319
 */

#include "tft_pantallas.h"

#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_ui.h"

#define SPLASH_Y       40
#define MARCO_X        3
#define MARCO_Y        (TFT_CONTENIDO_Y + 49u)
#define OPCION_Y0      (TFT_CONTENIDO_Y + 77u)
#define OPCION_PASO    30u
#define ILUS_LADO      200u
#define ILUS_X         20
#define ILUS_Y         (TFT_CONTENIDO_Y + 20u)

static const char *const k_opciones[TFT_SECCIONES] = {
  "INDUCTANCE METER",
  "SIGNAL GENERATOR",
  "QUALITY METER",
};

static tft_capas_t s_capas_menu;
static ui_field_t s_opcion[TFT_SECCIONES];

const tft_imagen_pal_t *tft_pant_fondo(void)
{
  return tft_img_pal(IMG_MENU_FONDO);
}

void tft_pant_splash(ili9341_t *lcd)
{
  if (NULL == lcd)
    return;
  const tft_imagen_pal_t *img = tft_img_pal(IMG_SPLASH);
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, 0, 240, SPLASH_Y);
  tft_img_dibujar(lcd, img, 0, SPLASH_Y);
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, (int16_t)(SPLASH_Y + img->alto), 240,
                    (uint16_t)(320u - SPLASH_Y - img->alto));
}

void tft_pant_menu_seleccion(ili9341_t *lcd, uint8_t seleccion)
{
  for (uint8_t i = 0u; i < TFT_SECCIONES; ++i) {
    ui_field_set_colors(&s_opcion[i], (i == seleccion) ? TFT_COLOR_FOCO : TFT_COLOR_TEXTO,
                        TFT_COLOR_NEGRO);
    ui_field_render(lcd, &s_opcion[i]);
  }
}

void tft_pant_menu(ili9341_t *lcd, uint8_t seleccion)
{
  if (NULL == lcd)
    return;
  memset(&s_capas_menu, 0, sizeof s_capas_menu);
  s_capas_menu.color = TFT_COLOR_NEGRO;
  s_capas_menu.n = 2u;
  s_capas_menu.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, (int16_t)TFT_CONTENIDO_Y, TFT_CAPA_OPACA };
  s_capas_menu.capa[1] = (tft_capa_t){ tft_img_pal(IMG_MENU_MARCO), MARCO_X, (int16_t)MARCO_Y,
                                       TFT_CAPA_MEZCLA };
  tft_capas_dibujar(lcd, &s_capas_menu, 0, (int16_t)TFT_CONTENIDO_Y, 240, TFT_CONTENIDO_ALTO);

  for (uint8_t i = 0u; i < TFT_SECCIONES; ++i) {
    uint8_t largo = (uint8_t)strlen(k_opciones[i]);
    ui_field_init(&s_opcion[i], (uint16_t)((240u - largo * 11u) / 2u),
                  (uint16_t)(OPCION_Y0 + i * OPCION_PASO), largo, &ili9341_font_11x18,
                  TFT_COLOR_TEXTO, TFT_COLOR_NEGRO);
    ui_field_set_capas(&s_opcion[i], &s_capas_menu);
    ui_field_printf(&s_opcion[i], "%s", k_opciones[i]);
  }
  tft_pant_menu_seleccion(lcd, seleccion);
}

void tft_pant_ilustracion(ili9341_t *lcd, tft_seccion_t seccion)
{
  static const img_pal_id_t ids[TFT_SECCIONES] = {
    IMG_ILUS_INDUCTOMETRO, IMG_ILUS_GENERADOR, IMG_ILUS_QMETRO
  };
  if ((NULL == lcd) || ((unsigned)seccion >= (unsigned)TFT_SECCIONES))
    return;
  /* negro alrededor (sin pintar debajo de la imagen: no parpadea) */
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, (int16_t)TFT_CONTENIDO_Y, 240,
                    (uint16_t)(ILUS_Y - TFT_CONTENIDO_Y));
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, (int16_t)ILUS_Y, ILUS_X, ILUS_LADO);
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, (int16_t)(ILUS_X + ILUS_LADO), (int16_t)ILUS_Y,
                    (uint16_t)(240u - ILUS_X - ILUS_LADO), ILUS_LADO);
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, (int16_t)(ILUS_Y + ILUS_LADO), 240,
                    (uint16_t)(320u - ILUS_Y - ILUS_LADO));
  tft_img_dibujar(lcd, tft_img_pal(ids[seccion]), ILUS_X, (int16_t)ILUS_Y);
}
