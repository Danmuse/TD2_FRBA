/*
 * tft_pantallas.c
 *
 * Splash, menu e ilustraciones (ver tft_pantallas.h).
 *
 * Geometria (portrait 240x320; C = TFT_CONTENIDO_Y = 50):
 *   splash        imagen 240x240 de la W25Q128 en (0,40); bandas negras
 *                 arriba y abajo
 *   menu          capas en (0,C) 240x240: fondo opaco + marco de 234x141
 *                 en (3,C+49), centrado en el contenido, con el interior
 *                 liso en TFT_COLOR_MENU_INTERIOR; dentro, la opcion actual
 *                 en dos lineas 16x26 centradas (x = (240 - ancho) / 2), en
 *                 y C+89 y C+121
 *   ilustracion   imagen 240x240 de la W25Q128 en (0,C), todo el
 *                 contenido; debajo, la zona de la ayuda con el separador
 *                 y sin texto
 *   respaldo      si una imagen de la W25Q128 no se puede leer: el fondo
 *                 del menu en su lugar, con dos lineas 16x26 centradas en
 *                 y +89 y +121 (las del menu, sin el marco)
 */

#include "tft_pantallas.h"

#include <string.h>

#include "ili9341_gfx.h"
#include "tft_ayuda.h"
#include "tft_colores.h"
#include "tft_img_flash.h"
#include "tft_ui.h"

#define SPLASH_Y       40
#define MARCO_X        3
#define MARCO_Y        (TFT_CONTENIDO_Y + 49u)
#define LINEA_Y0       (TFT_CONTENIDO_Y + 89u)
#define LINEA_PASO     32u
#define MENU_FUENTE    ili9341_font_16x26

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
static tft_capas_t s_capas_respaldo;

/* Respaldo de una imagen de 240x240 de la W25Q128 que no se pudo leer: el
 * fondo del menu en (0,y) con dos lineas centradas, en las alturas de las
 * del menu */
static void respaldo(ili9341_t *lcd, int16_t y, const char *l1, const char *l2)
{
  const char *const lineas[2] = { l1, l2 };
  memset(&s_capas_respaldo, 0, sizeof s_capas_respaldo);
  s_capas_respaldo.n = 1u;
  s_capas_respaldo.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, y, TFT_CAPA_OPACA, 0u };
  tft_capas_dibujar(lcd, &s_capas_respaldo, 0, y, TFT_FLASH_ANCHO, TFT_FLASH_ALTO);
  for (uint8_t i = 0u; i < 2u; ++i) {
    ui_field_t campo;
    const uint16_t n = (uint16_t)strlen(lineas[i]);
    const uint16_t x = (uint16_t)((240u - n * MENU_FUENTE.width) / 2u);
    ui_field_init(&campo, x, (uint16_t)(y + 89 + i * (int16_t)LINEA_PASO), (uint8_t)n, &MENU_FUENTE,
                  TFT_COLOR_TEXTO, TFT_COLOR_NEGRO);
    ui_field_set_capas(&campo, &s_capas_respaldo);
    ui_field_printf(&campo, "%s", lineas[i]);
    ui_field_render(lcd, &campo);
  }
}

const tft_imagen_pal_t *tft_pant_fondo(void)
{
  return tft_img_pal(IMG_MENU_FONDO);
}

void tft_pant_splash(ili9341_t *lcd)
{
  if (NULL == lcd)
    return;
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, 0, 240, SPLASH_Y);
  if (!tft_img_flash_dibujar(lcd, FMAP_ID_SPLASH, 0, SPLASH_Y))
    respaldo(lcd, SPLASH_Y, "InducQGen", "v3.0");
  ili9341_fill_rect(lcd, TFT_COLOR_NEGRO, 0, (int16_t)(SPLASH_Y + TFT_FLASH_ALTO), 240,
                    (uint16_t)(320u - SPLASH_Y - TFT_FLASH_ALTO));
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
  /* el borde brilla sobre el fondo y el interior del marco lo tapa con el
   * color liso, como en el prototipo */
  s_capas_menu.color = TFT_COLOR_MENU_INTERIOR;
  s_capas_menu.capa[1] = (tft_capa_t){ tft_img_pal(IMG_MENU_MARCO), MARCO_X, (int16_t)MARCO_Y,
                                       TFT_CAPA_RECUADRO, 0u };
  tft_capas_dibujar(lcd, &s_capas_menu, 0, (int16_t)TFT_CONTENIDO_Y, 240, TFT_CONTENIDO_ALTO);

  memset(s_linea, 0, sizeof s_linea);    /* nada escrito: no hay restos */
  tft_pant_menu_seleccion(lcd, seleccion);
}

void tft_pant_ilustracion(ili9341_t *lcd, tft_seccion_t seccion)
{
  static const uint8_t ids[TFT_SECCIONES] = { FMAP_ID_INDUC, FMAP_ID_SIG, FMAP_ID_QMETER };
  if ((NULL == lcd) || ((unsigned)seccion >= (unsigned)TFT_SECCIONES))
    return;
  if (!tft_img_flash_dibujar(lcd, ids[seccion], 0, (int16_t)TFT_CONTENIDO_Y))
    respaldo(lcd, (int16_t)TFT_CONTENIDO_Y, k_opciones[seccion][0], k_opciones[seccion][1]);
  tft_ayuda_vacia(lcd);
}
