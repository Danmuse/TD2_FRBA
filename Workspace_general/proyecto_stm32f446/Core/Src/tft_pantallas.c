/*
 * tft_pantallas.c
 *
 * Splash, menu e ilustraciones (ver tft_pantallas.h).
 *
 * Geometria (portrait 240x320; C = TFT_CONTENIDO_Y, 50 con la ayuda de
 * 30 px):
 *   splash        imagen 240x240 en (0,40); bandas negras arriba y abajo
 *   menu          capas en (0,C) 240x240: fondo opaco + marco de 234x141
 *                 en (3,C+49), centrado en el contenido; dentro, la opcion
 *                 actual en dos lineas 16x26 centradas (x = (240 - ancho)
 *                 / 2), en y C+89 y C+121
 *   ilustracion   imagen 240x240 en (0,C), todo el contenido; debajo, la
 *                 zona de la ayuda con el separador y sin texto
 */

#include "tft_pantallas.h"

#include <string.h>

#include "ili9341_gfx.h"
#include "tft_ayuda.h"
#include "tft_colores.h"
#include "tft_ui.h"

#define SPLASH_Y       40
#define MARCO_X        3
#define MARCO_Y        (TFT_CONTENIDO_Y + 49u)
#define LINEA_Y0       (TFT_CONTENIDO_Y + 89u)
#define LINEA_PASO     32u
#define MENU_FUENTE    ili9341_font_16x26

/* Variante del menu, para elegirla con las maquetas: 0 = el texto sobre el
 * interior del marco, con el fondo; 1 = el interior liso y oscuro, como en
 * el prototipo (MENU_FRAME_BACKGROUND_COLOR) */
#ifndef TFT_MENU_INTERIOR_OSCURO
#define TFT_MENU_INTERIOR_OSCURO  0
#endif

/* la opcion actual, en dos lineas (mismo orden que tft_seccion_t) */
static const char *const k_opciones[TFT_SECCIONES][2] = {
  { "INDUCTANCE", "METER" },
  { "SIGNAL", "GENERATOR" },
  { "QUALITY", "METER" },
};

/* linea de texto centrada dentro del marco */
typedef struct {
  ui_field_t  campo;
  const char *texto;     /* lo que muestra (NULL: nada)          */
  uint16_t    x0;        /* extension dibujada [x0, x1)          */
  uint16_t    x1;
} linea_t;

static tft_capas_t s_capas_menu;
static linea_t     s_linea[2];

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

/* Pone txt centrado en la linea i. Cada pixel se escribe una sola vez: las
 * celdas del texto nuevo (compuestas sobre las capas) y, con las capas
 * solas, lo que quedaba del texto anterior a los costados. No parpadea. */
static void linea_poner(ili9341_t *lcd, uint8_t i, const char *txt)
{
  linea_t *l = &s_linea[i];
  const ili9341_font_t *f = &MENU_FUENTE;
  const uint16_t y = (uint16_t)(LINEA_Y0 + i * LINEA_PASO);
  const uint16_t n = (uint16_t)strlen(txt);
  const uint16_t w = (uint16_t)(n * f->width);
  const uint16_t x = (uint16_t)((240u - w) / 2u);

  if ((NULL != l->texto) && (0 == strcmp(l->texto, txt)))
    return;
  if (l->x0 < x) {                       /* resto a la izquierda */
    uint16_t hasta = (l->x1 < x) ? l->x1 : x;
    tft_capas_dibujar(lcd, &s_capas_menu, (int16_t)l->x0, (int16_t)y, (uint16_t)(hasta - l->x0), f->height);
  }
  if (l->x1 > x + w) {                   /* resto a la derecha */
    uint16_t desde = (l->x0 > x + w) ? l->x0 : (uint16_t)(x + w);
    tft_capas_dibujar(lcd, &s_capas_menu, (int16_t)desde, (int16_t)y, (uint16_t)(l->x1 - desde), f->height);
  }
  ui_field_init(&l->campo, x, y, (uint8_t)n, f, TFT_COLOR_TEXTO, TFT_COLOR_NEGRO);
  ui_field_set_capas(&l->campo, &s_capas_menu);
  ui_field_printf(&l->campo, "%s", txt);
  ui_field_render(lcd, &l->campo);
  l->texto = txt;
  l->x0 = x;
  l->x1 = (uint16_t)(x + w);
}

void tft_pant_menu_seleccion(ili9341_t *lcd, uint8_t seleccion)
{
  if ((NULL == lcd) || (seleccion >= TFT_SECCIONES))
    return;
  for (uint8_t i = 0u; i < 2u; ++i)
    linea_poner(lcd, i, k_opciones[seleccion][i]);
}

void tft_pant_menu(ili9341_t *lcd, uint8_t seleccion)
{
  if (NULL == lcd)
    return;
  memset(&s_capas_menu, 0, sizeof s_capas_menu);
  s_capas_menu.n = 2u;
  s_capas_menu.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, (int16_t)TFT_CONTENIDO_Y, TFT_CAPA_OPACA, 0u };
#if TFT_MENU_INTERIOR_OSCURO
  /* el interior del marco tapa el fondo con el color liso */
  s_capas_menu.color = TFT_COLOR_MENU_INTERIOR;
  s_capas_menu.capa[1] = (tft_capa_t){ tft_img_pal(IMG_MENU_MARCO), MARCO_X, (int16_t)MARCO_Y,
                                       TFT_CAPA_RECUADRO, 0u };
#else
  s_capas_menu.color = TFT_COLOR_NEGRO;
  s_capas_menu.capa[1] = (tft_capa_t){ tft_img_pal(IMG_MENU_MARCO), MARCO_X, (int16_t)MARCO_Y,
                                       TFT_CAPA_MEZCLA, 0u };
#endif
  tft_capas_dibujar(lcd, &s_capas_menu, 0, (int16_t)TFT_CONTENIDO_Y, 240, TFT_CONTENIDO_ALTO);

  memset(s_linea, 0, sizeof s_linea);    /* nada escrito: no hay restos */
  tft_pant_menu_seleccion(lcd, seleccion);
}

void tft_pant_ilustracion(ili9341_t *lcd, tft_seccion_t seccion)
{
  static const img_pal_id_t ids[TFT_SECCIONES] = {
    IMG_ILUS_INDUCTOMETRO, IMG_ILUS_GENERADOR, IMG_ILUS_QMETRO
  };
  if ((NULL == lcd) || ((unsigned)seccion >= (unsigned)TFT_SECCIONES))
    return;
  tft_img_dibujar(lcd, tft_img_pal(ids[seccion]), 0, (int16_t)TFT_CONTENIDO_Y);
  tft_ayuda_vacia(lcd);
}
