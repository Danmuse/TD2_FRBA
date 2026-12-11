/*
 * tft_pant_ajustes.c
 *
 * Pantalla USER SETTINGS (ver tft_pant_ajustes.h).
 */

#include "tft_pant_ajustes.h"

#include <string.h>

#include "ili9341_gfx.h"
#include "tft_colores.h"
#include "tft_image.h"
#include "tft_pantallas.h"
#include "tft_ui.h"
#include "ui_formato.h"

#define FILAS_MAX  4u
_Static_assert(INTERFAZ_AJUSTES <= FILAS_MAX, "mas de 4 ajustes: hay que paginar USER SETTINGS");
_Static_assert(1u + FILAS_MAX <= TFT_CAPAS_MAX, "el fondo y un recuadro por fila");

#define CONT_Y       TFT_CONTENIDO_Y
#define TITULO       "USER SETTINGS"
#define TITULO_Y     (CONT_Y + 2u)
#define FILA_Y0      30u        /* recuadro de la fila 0, relativo al contenido */
#define FILA_PASO    54u
#define CAJA_X       12
#define TEXTO_DY     13u        /* del recuadro al texto                        */
#define NOMBRE_X     26u
#define VALOR_LARGO  UI_FMT_MAX_AJUSTE
#define VALOR_X      (214u - VALOR_LARGO * 11u)   /* termina en x = 214         */
#define NOMBRE_MAX   ((VALOR_X - NOMBRE_X) / 11u)  /* 11 caracteres              */
#define SIN_FILA     0xFFu

static tft_capas_t    s_capas;
static ui_field_t     s_nombre[INTERFAZ_AJUSTES];
static ui_field_t     s_valor[INTERFAZ_AJUSTES];
static tft_aj_vista_t s_dibujado;

static int16_t fila_y(uint8_t k)
{
  return (int16_t)(CONT_Y + FILA_Y0 + (uint16_t)k * FILA_PASO);
}

static const tft_imagen_pal_t *recuadro(bool rojo)
{
  return tft_img_pal(rojo ? IMG_CAJA_ANCHA_ROJA : IMG_CAJA_ANCHA);
}

static uint8_t fila_con_foco(const tft_aj_vista_t *v)
{
  return (v->foco < (uint8_t)INTERFAZ_AJUSTES) ? v->foco : SIN_FILA;
}

static uint16_t color_nombre(bool rojo)
{
  return rojo ? TFT_COLOR_FOCO : TFT_COLOR_ROTULO;
}

/* contenido de los valores segun la vista (solo RAM) */
static void valores(const tft_aj_vista_t *v)
{
  char txt[UI_FIELD_MAX_LEN + 1u];
  for (uint8_t k = 0u; k < (uint8_t)INTERFAZ_AJUSTES; ++k) {
    const bool oculto = v->editando && !v->visible && (v->foco == k);
    ui_fmt_ajuste(txt, sizeof txt, interfaz_ajuste_definicion((interfaz_ajuste_t)k), v->valor[k]);
    ui_field_printf(&s_valor[k], "%*s", (int)VALOR_LARGO, oculto ? "" : txt);
  }
}

static void render_fila(ili9341_t *lcd, uint8_t k)
{
  ui_field_render(lcd, &s_nombre[k]);
  ui_field_render(lcd, &s_valor[k]);
}

/* pone el recuadro de la fila k normal o rojo y lo redibuja con el nombre
 * y el valor encima (los dos estan adentro del recuadro) */
static void foco_fila(ili9341_t *lcd, uint8_t k, bool rojo)
{
  const tft_imagen_pal_t *img = recuadro(rojo);
  s_capas.capa[1u + k].img = img;
  tft_capas_dibujar(lcd, &s_capas, CAJA_X, fila_y(k), img->ancho, img->alto);
  ui_field_set_colors(&s_nombre[k], color_nombre(rojo), TFT_COLOR_NEGRO);
  ui_field_invalidate(&s_nombre[k]);
  ui_field_invalidate(&s_valor[k]);
  render_fila(lcd, k);
}

void tft_pant_aj_actualizar(ili9341_t *lcd, const tft_aj_vista_t *v)
{
  if ((NULL == lcd) || (NULL == v))
    return;

  const uint8_t antes = fila_con_foco(&s_dibujado);
  const uint8_t ahora = fila_con_foco(v);
  if (antes != ahora) {
    if (SIN_FILA != antes)
      foco_fila(lcd, antes, false);
    if (SIN_FILA != ahora)
      foco_fila(lcd, ahora, true);
  }

  valores(v);
  for (uint8_t k = 0u; k < (uint8_t)INTERFAZ_AJUSTES; ++k)
    render_fila(lcd, k);
  s_dibujado = *v;
}

void tft_pant_aj_dibujar(ili9341_t *lcd, const tft_aj_vista_t *v)
{
  if ((NULL == lcd) || (NULL == v))
    return;
  const uint8_t fila = fila_con_foco(v);

  memset(&s_capas, 0, sizeof s_capas);
  s_capas.color = TFT_COLOR_NEGRO;
  s_capas.n = (uint8_t)(1u + INTERFAZ_AJUSTES);
  s_capas.capa[0] = (tft_capa_t){ tft_pant_fondo(), 0, (int16_t)CONT_Y, TFT_CAPA_OPACA, 0u };
  for (uint8_t k = 0u; k < (uint8_t)INTERFAZ_AJUSTES; ++k) {
    const interfaz_ajuste_def_t *d = interfaz_ajuste_definicion((interfaz_ajuste_t)k);
    const bool rojo = (k == fila);
    size_t largo = strlen(d->nombre);
    if (largo > NOMBRE_MAX)
      largo = NOMBRE_MAX;
    /* el borde brilla sobre el fondo y el interior queda negro (s_capas.color) */
    s_capas.capa[1u + k] = (tft_capa_t){ recuadro(rojo), CAJA_X, fila_y(k), TFT_CAPA_RECUADRO, 0u };
    ui_field_init(&s_nombre[k], NOMBRE_X, (uint16_t)(fila_y(k) + TEXTO_DY), (uint8_t)largo,
                  &ili9341_font_11x18, color_nombre(rojo), TFT_COLOR_NEGRO);
    ui_field_set_capas(&s_nombre[k], &s_capas);
    ui_field_printf(&s_nombre[k], "%.*s", (int)largo, d->nombre);
    ui_field_init(&s_valor[k], VALOR_X, (uint16_t)(fila_y(k) + TEXTO_DY), (uint8_t)VALOR_LARGO,
                  &ili9341_font_11x18, TFT_COLOR_VALOR, TFT_COLOR_NEGRO);
    ui_field_set_capas(&s_valor[k], &s_capas);
  }

  tft_capas_dibujar(lcd, &s_capas, 0, (int16_t)CONT_Y, 240, TFT_CONTENIDO_ALTO);
  ui_texto_capas(lcd, (uint16_t)((240u - strlen(TITULO) * 11u) / 2u), TITULO_Y, &ili9341_font_11x18,
                 TFT_COLOR_TEXTO, &s_capas, TITULO);
  valores(v);
  for (uint8_t k = 0u; k < (uint8_t)INTERFAZ_AJUSTES; ++k)
    render_fila(lcd, k);
  s_dibujado = *v;
}
