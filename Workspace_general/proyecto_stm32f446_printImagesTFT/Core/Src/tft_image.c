/*
 * tft_image.c
 *
 * Implementacion del dibujo de imagenes RGB565 por DMA para el ILI9341.
 * Ver tft_image.h para el flujo de trabajo completo.
 */

#include "tft_image.h"
#include "ili9341_gfx.h"

#include <stdbool.h>

/* ------------------------------------------------------------------ */
/* INCLUDES DE LAS IMAGENES GENERADAS POR img2c.py                     */
/* IMPORTANTE: los img_*.h contienen los datos y se incluyen SOLO aca. */
/* ------------------------------------------------------------------ */
//#include "img_test_pattern.h"
//#include "img_la_cobra.h"

/* ------------------------------------------------------------------ */
/* TABLA DEL REGISTRO (debe seguir el mismo orden que img_id_t)        */
/* ------------------------------------------------------------------ */
static const tft_image_t *const g_imagenes[IMG_CANTIDAD] = {
  //[IMG_TEST_PATTERN] = &img_test_pattern,
  //[IMG_LA_COBRA] = &img_la_cobra,/* [IMG_LOGO] = &img_logo, ... tus imagenes aca */
};

/*
 * Tamano maximo de cada transferencia DMA, en bytes.
 * Debe ser PAR (para no partir un pixel de 16 bits al medio) y menor a
 * 65535 (el parametro Size del HAL es uint16_t). Una pantalla completa
 * (153600 bytes) se envia en 5 transferencias de hasta 32 KB.
 */
#define TFT_IMG_CHUNK_BYTES  (32768u)

/*
 * Area cubierta por la ultima imagen mostrada con tft_show_fullscreen.
 * La usa el modo TFT_FONDO_AUTO para decidir si hace falta limpiar.
 * 0xFFFF significa "estado desconocido/sucio" (al arrancar, o despues de
 * un dibujo en posicion arbitraria).
 */
static uint16_t s_ultimo_w = 0xFFFFu;
static uint16_t s_ultimo_h = 0xFFFFu;

void tft_draw_buffer(ili9341_t *lcd, int16_t x, int16_t y,
                     uint16_t w, uint16_t h, const uint16_t *data)
{
  if ((NULL == lcd) || (NULL == data) || (0u == w) || (0u == h))
    return;

  /* El bloque debe entrar completo en la pantalla */
  if ((x < 0) || (y < 0) ||
      ((int32_t)x + (int32_t)w > (int32_t)lcd->screen_size.width) ||
      ((int32_t)y + (int32_t)h > (int32_t)lcd->screen_size.height))
    return;

  uint32_t remaining = (uint32_t)w * (uint32_t)h * 2u;   /* bytes totales */
  const uint8_t *ptr = (const uint8_t *)data;

  /* 1) Definir la ventana de destino en la GRAM del ILI9341
   *    (comandos 0x2A columna, 0x2B fila, 0x2C write) */
  ili9341_spi_tft_set_address_rect(lcd, (uint16_t)x, (uint16_t)y,
                                   (uint16_t)(x + w - 1),
                                   (uint16_t)(y + h - 1));

  /* 2) Seleccionar el TFT y poner DC en alto = "lo que sigue son datos" */
  ili9341_spi_tft_select(lcd);
  HAL_GPIO_WritePin(lcd->data_command_port, lcd->data_command_pin,
                    __GPIO_PIN_SET__);

  /* 3) Transmitir por DMA directo desde flash, en bloques */
  while (remaining > 0u) {
    uint16_t chunk = (remaining > TFT_IMG_CHUNK_BYTES)
                       ? (uint16_t)TFT_IMG_CHUNK_BYTES
                       : (uint16_t)remaining;
    /* transmit_color espera el tamano en BYTES y datos ya byte-swapped;
     * con ibYes espera a que el DMA termine antes de volver */
    ili9341_transmit_color(lcd, chunk, (uint16_t *)ptr, ibYes);
    ptr += chunk;
    remaining -= chunk;
  }

  /* 4) Liberar el chip select */
  ili9341_spi_tft_release(lcd);

  /* Un dibujo en posicion arbitraria puede dejar contenido en cualquier
   * lado de la pantalla: invalida el rastreo del modo AUTO.
   * (tft_show_fullscreen vuelve a fijar el estado despues de dibujar.) */
  s_ultimo_w = 0xFFFFu;
  s_ultimo_h = 0xFFFFu;
}

void tft_draw_image(ili9341_t *lcd, int16_t x, int16_t y, const tft_image_t *img)
{
  if (NULL == img)
    return;
  tft_draw_buffer(lcd, x, y, img->width, img->height, img->data);
}

const tft_image_t *tft_get_image(img_id_t id)
{
  if ((id < 0) || (id >= IMG_CANTIDAD))
    return NULL;
  return g_imagenes[id];
}

void tft_show_fullscreen(ili9341_t *lcd, img_id_t id, tft_fondo_t fondo)
{
  const tft_image_t *img = tft_get_image(id);

  if ((NULL == lcd) || (NULL == img))
    return;

  /* Imagen mas grande que la pantalla: no se dibuja (conversion incorrecta) */
  if ((img->width > lcd->screen_size.width) ||
      (img->height > lcd->screen_size.height))
    return;

  /* Si la imagen tapa la pantalla entera, ningun fill tiene sentido */
  bool cubre_pantalla = (img->width  >= lcd->screen_size.width) &&
                        (img->height >= lcd->screen_size.height);

  /* La imagen nueva tapa por completo el area de la anterior?
   * (todas van centradas, asi que alcanza con comparar dimensiones) */
  bool cubre_anterior = (img->width  >= s_ultimo_w) &&
                        (img->height >= s_ultimo_h);

  bool limpiar;
  switch (fondo) {
    case TFT_FONDO_MANTENER: limpiar = false;                              break;
    case TFT_FONDO_LIMPIAR:  limpiar = !cubre_pantalla;                    break;
    case TFT_FONDO_AUTO:
    default:                 limpiar = !cubre_pantalla && !cubre_anterior; break;
  }

  if (limpiar)
    ili9341_fill_screen(lcd, ILI9341_BLACK);

  int16_t x = (int16_t)((lcd->screen_size.width - img->width) / 2u);
  int16_t y = (int16_t)((lcd->screen_size.height - img->height) / 2u);

  tft_draw_buffer(lcd, x, y, img->width, img->height, img->data);

  /* Registrar el area que quedo cubierta (tft_draw_buffer la habia
   * invalidado al final de su ejecucion) */
  s_ultimo_w = img->width;
  s_ultimo_h = img->height;
}
