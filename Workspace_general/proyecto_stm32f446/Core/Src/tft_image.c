/*
 * tft_image.c
 *
 * Implementacion del dibujo de imagenes para el ILI9341: RGB565 directo
 * desde flash por DMA, e imagenes con paleta de 8 bits decodificadas por
 * lineas (doble buffer), en capas y con texto compuesto encima.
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
#include "img_logo.h"
#include "img_bat_0.h"
#include "img_bat_1.h"
#include "img_bat_2.h"
#include "img_bat_3.h"
#include "img_bat_4.h"
#include "img_bat_c.h"
#include "img_menu_fondo.h"
#include "img_menu_marco.h"
#include "img_caja_chica.h"
#include "img_caja_ancha.h"

/* ------------------------------------------------------------------ */
/* TABLA DEL REGISTRO RGB565 (debe seguir el mismo orden que img_id_t) */
/* +1: sin imagenes RGB565 el arreglo no queda de tamano cero (no es   */
/* C valido); la ultima entrada queda siempre en NULL.                 */
/* ------------------------------------------------------------------ */
static const tft_image_t *const g_imagenes[IMG_CANTIDAD + 1] = {
  //[IMG_TEST_PATTERN] = &img_test_pattern,
  //[IMG_LA_COBRA] = &img_la_cobra,/* [IMG_LOGO] = &img_logo, ... tus imagenes aca */
  NULL
};

/* ------------------------------------------------------------------ */
/* TABLA DEL REGISTRO CON PALETA (mismo orden que img_pal_id_t)        */
/* ------------------------------------------------------------------ */
static const tft_imagen_pal_t *const s_img_pal[IMG_PAL_CANTIDAD] = {
  [IMG_LOGO]              = &img_logo,
  [IMG_BAT_0]             = &img_bat_0,
  [IMG_BAT_1]             = &img_bat_1,
  [IMG_BAT_2]             = &img_bat_2,
  [IMG_BAT_3]             = &img_bat_3,
  [IMG_BAT_4]             = &img_bat_4,
  [IMG_BAT_CARGANDO]      = &img_bat_c,
  [IMG_MENU_FONDO]        = &img_menu_fondo,
  [IMG_MENU_MARCO]        = &img_menu_marco,
  [IMG_CAJA_CHICA]        = &img_caja_chica,
  [IMG_CAJA_CHICA_ROJA]   = &img_caja_chica_roja,
  [IMG_CAJA_ANCHA]        = &img_caja_ancha,
  [IMG_CAJA_ANCHA_ROJA]   = &img_caja_ancha_roja,
};

/*
 * Tamano maximo de cada transferencia DMA, en bytes.
 * Debe ser PAR (para no partir un pixel de 16 bits al medio) y menor a
 * 65535 (el parametro Size del HAL es uint16_t). Una pantalla completa
 * (153600 bytes) se envia en 5 transferencias de hasta 32 KB.
 */
#define TFT_IMG_CHUNK_BYTES  (32768u)

/* Cada uno de los dos buffers de decodificacion (pixeles): una fila de
 * pantalla completa o varias filas de un rectangulo angosto. */
#define TFT_IMG_BUF_PX       (480u)

/*
 * Area cubierta por la ultima imagen mostrada con tft_show_fullscreen.
 * La usa el modo TFT_FONDO_AUTO para decidir si hace falta limpiar.
 * 0xFFFF significa "estado desconocido/sucio" (al arrancar, o despues de
 * un dibujo en posicion arbitraria).
 */
static uint16_t s_ultimo_w = 0xFFFFu;
static uint16_t s_ultimo_h = 0xFFFFu;

/* Doble buffer de decodificacion y buffer de una celda de texto */
static uint16_t s_linea[2][TFT_IMG_BUF_PX];
static uint16_t s_celda[TFT_CELDA_MAX_PX];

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

/* En variable (no constante) para que, con IMG_CANTIDAD = 0, la
 * comparacion de abajo no sea "siempre verdadera" (-Wtype-limits) */
static const uint32_t s_img_cantidad = (uint32_t)IMG_CANTIDAD;

const tft_image_t *tft_get_image(img_id_t id)
{
  if ((uint32_t)id >= s_img_cantidad)   /* tambien descarta negativos */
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

/* ================================================================== */
/* PALETA DE 8 BITS                                                    */
/* ================================================================== */

static inline uint16_t swap16(uint16_t v)
{
  return (uint16_t)((uint16_t)(v << 8) | (uint16_t)(v >> 8));
}

const tft_imagen_pal_t *tft_img_pal(img_pal_id_t id)
{
  if ((uint32_t)id >= (uint32_t)IMG_PAL_CANTIDAD)   /* tambien descarta negativos */
    return NULL;
  return s_img_pal[id];
}

/* --- Origen de los datos: hoy, la flash interna (acceso directo) --- */

const uint16_t *tft_img_leer_paleta(const tft_imagen_pal_t *img)
{
  return img->paleta;
}

const uint8_t *tft_img_leer_indices(const tft_imagen_pal_t *img, uint8_t pieza,
                                    uint16_t x, uint16_t y, uint16_t n)
{
  const tft_pieza_t *p = &img->piezas[pieza];
  (void)n;   /* con la W25Q128: cantidad de bytes a leer */
  return &p->indices[(uint32_t)y * p->ancho + x];
}

const tft_tramo_t *tft_img_leer_interior(const tft_imagen_pal_t *img, uint16_t y)
{
  return &img->interior[y];
}

ili9341_color_t tft_img_pixel(const tft_imagen_pal_t *img, int16_t x, int16_t y)
{
  if (NULL == img)
    return 0u;
  for (uint8_t k = 0u; k < img->n_piezas; ++k) {
    const tft_pieza_t *p = &img->piezas[k];
    int32_t px = (int32_t)x - p->dx;
    int32_t py = (int32_t)y - p->dy;
    if ((px >= 0) && (py >= 0) && (px < (int32_t)p->ancho) && (py < (int32_t)p->alto)) {
      const uint8_t *i = tft_img_leer_indices(img, k, (uint16_t)px, (uint16_t)py, 1u);
      return swap16(tft_img_leer_paleta(img)[*i]);
    }
  }
  return 0u;
}

/* --- Capas --- */

uint16_t tft_mezclar565(uint16_t fondo, uint16_t capa)
{
  uint32_t cr = ((uint32_t)capa >> 11) & 0x1Fu;
  uint32_t cg = ((uint32_t)capa >> 5) & 0x3Fu;
  uint32_t cb = (uint32_t)capa & 0x1Fu;

  /* m: canal maximo de la capa en escala de 6 bits (0..63) */
  uint32_t m = (cr << 1) | (cr >> 4);
  if (cg > m)
    m = cg;
  if (((cb << 1) | (cb >> 4)) > m)
    m = (cb << 1) | (cb >> 4);
  if (0u == m)
    return fondo;

  uint32_t k = 63u - m;
  uint32_t r = ((((uint32_t)fondo >> 11) & 0x1Fu) * k + 31u) / 63u + cr;
  uint32_t g = ((((uint32_t)fondo >> 5) & 0x3Fu) * k + 31u) / 63u + cg;
  uint32_t b = (((uint32_t)fondo & 0x1Fu) * k + 31u) / 63u + cb;
  if (r > 0x1Fu)
    r = 0x1Fu;
  if (g > 0x3Fu)
    g = 0x3Fu;
  if (b > 0x1Fu)
    b = 0x1Fu;
  return (uint16_t)((r << 11) | (g << 5) | b);
}

/* Fila de la imagen de la capa que va en la fila y de pantalla, o -1 si la
 * capa no cubre esa fila. Con la capa mas alta que la imagen, la fila del
 * medio se repite: las de arriba y las de abajo quedan como en la imagen. */
static int32_t fila_imagen(const tft_capa_t *capa, int32_t y)
{
  const int32_t alto_img = (int32_t)capa->img->alto;
  const int32_t extra = (capa->alto > capa->img->alto)
                          ? (int32_t)capa->alto - alto_img : 0;
  const int32_t medio = alto_img / 2;
  const int32_t r = y - capa->y;
  if ((r < 0) || (r >= alto_img + extra))
    return -1;
  if (r <= medio)
    return r;
  if (r > medio + extra)
    return r - extra;
  return medio;
}

/* Capa RECUADRO: el tramo interior de la fila de la imagen tapa lo de
 * abajo con el color liso (dst: n pixeles desde la columna x) */
static void tapar_interior(const tft_capa_t *capa, int32_t x, int32_t fila,
                           uint16_t n, uint16_t *dst, uint16_t liso)
{
  const tft_imagen_pal_t *img = capa->img;
  if (NULL == img->interior)
    return;
  const tft_tramo_t *t = tft_img_leer_interior(img, (uint16_t)fila);
  int32_t a = (int32_t)capa->x + t->x0;
  int32_t b = (int32_t)capa->x + t->x1;
  if (a < x)
    a = x;
  if (b > x + (int32_t)n)
    b = x + (int32_t)n;
  for (int32_t i = a; i < b; ++i)
    dst[i - x] = liso;
}

/* Compone n pixeles de la fila de pantalla y, desde la columna x, en dst
 * (bytes del SPI) */
static void componer_fila(const tft_capas_t *c, int32_t x, int32_t y,
                          uint16_t n, uint16_t *dst)
{
  const uint16_t liso = swap16(c->color);
  for (uint16_t i = 0u; i < n; ++i)
    dst[i] = liso;

  for (uint8_t k = 0u; (k < c->n) && (k < TFT_CAPAS_MAX); ++k) {
    const tft_capa_t *capa = &c->capa[k];
    const tft_imagen_pal_t *img = capa->img;
    const uint16_t *pal = NULL;
    if (NULL == img)
      continue;
    const int32_t fila = fila_imagen(capa, y);
    if (fila < 0)
      continue;
    if (TFT_CAPA_RECUADRO == capa->modo)
      tapar_interior(capa, x, fila, n, dst, liso);

    for (uint8_t p = 0u; p < img->n_piezas; ++p) {
      const tft_pieza_t *pz = &img->piezas[p];
      if ((fila < (int32_t)pz->dy) || (fila >= (int32_t)pz->dy + (int32_t)pz->alto))
        continue;
      int32_t px = (int32_t)capa->x + pz->dx;
      int32_t a = (x > px) ? x : px;                          /* desde */
      int32_t b = (x + (int32_t)n < px + (int32_t)pz->ancho)  /* hasta */
                    ? x + (int32_t)n : px + (int32_t)pz->ancho;
      if (a >= b)
        continue;

      if (NULL == pal)
        pal = tft_img_leer_paleta(img);
      const uint8_t *idx = tft_img_leer_indices(img, p, (uint16_t)(a - px),
                                                (uint16_t)(fila - pz->dy), (uint16_t)(b - a));
      uint16_t *d = &dst[a - x];
      uint32_t cuantos = (uint32_t)(b - a);

      if (TFT_CAPA_OPACA == capa->modo) {
        for (uint32_t i = 0u; i < cuantos; ++i)
          d[i] = pal[idx[i]];
      } else {   /* MEZCLA y RECUADRO */
        for (uint32_t i = 0u; i < cuantos; ++i) {
          uint16_t v = pal[idx[i]];
          if (0u != v)   /* negro: transparente */
            d[i] = swap16(tft_mezclar565(swap16(d[i]), swap16(v)));
        }
      }
    }
  }
}

void tft_capas_componer(const tft_capas_t *c, int16_t x, int16_t y,
                        uint16_t w, uint16_t h, uint16_t *dst)
{
  if ((NULL == c) || (NULL == dst))
    return;
  for (uint16_t f = 0u; f < h; ++f)
    componer_fila(c, x, (int32_t)y + f, w, &dst[(uint32_t)f * w]);
}

void tft_capas_dibujar(ili9341_t *lcd, const tft_capas_t *c, int16_t x, int16_t y,
                       uint16_t w, uint16_t h)
{
  if ((NULL == lcd) || (NULL == c) || (0u == w) || (0u == h))
    return;

  /* Recorte a la pantalla (x1, y1 exclusivos) */
  int32_t x0 = x, y0 = y;
  int32_t x1 = (int32_t)x + w, y1 = (int32_t)y + h;
  if (x0 < 0)
    x0 = 0;
  if (y0 < 0)
    y0 = 0;
  if (x1 > (int32_t)lcd->screen_size.width)
    x1 = lcd->screen_size.width;
  if (y1 > (int32_t)lcd->screen_size.height)
    y1 = lcd->screen_size.height;
  if ((x0 >= x1) || (y0 >= y1))
    return;

  uint16_t ancho = (uint16_t)(x1 - x0);
  if (ancho > TFT_IMG_BUF_PX)
    return;   /* no pasa con una pantalla de 240 o 320 de ancho */
  uint16_t filas_bloque = (uint16_t)(TFT_IMG_BUF_PX / ancho);

  ili9341_spi_tft_set_address_rect(lcd, (uint16_t)x0, (uint16_t)y0,
                                   (uint16_t)(x1 - 1), (uint16_t)(y1 - 1));
  ili9341_spi_tft_select(lcd);
  HAL_GPIO_WritePin(lcd->data_command_port, lcd->data_command_pin,
                    __GPIO_PIN_SET__);

  /* Doble buffer: se arma un bloque mientras el DMA envia el otro. Antes
   * de lanzar un bloque se espera al DMA anterior, asi un buffer nunca se
   * escribe mientras sale. */
  uint8_t b = 0u;
  for (int32_t fila = y0; fila < y1; ) {
    uint16_t n = filas_bloque;
    if ((int32_t)n > y1 - fila)
      n = (uint16_t)(y1 - fila);
    uint16_t *buf = s_linea[b];
    for (uint16_t r = 0u; r < n; ++r)
      componer_fila(c, x0, fila + r, ancho, &buf[(uint32_t)r * ancho]);

    ili9341_transmit_wait(lcd);
    ili9341_transmit_color(lcd, (uint16_t)((uint32_t)n * ancho * 2u), buf, ibNo);

    b ^= 1u;
    fila += n;
  }
  ili9341_transmit_wait(lcd);
  ili9341_spi_tft_release(lcd);

  s_ultimo_w = 0xFFFFu;
  s_ultimo_h = 0xFFFFu;
}

void tft_img_dibujar(ili9341_t *lcd, const tft_imagen_pal_t *img, int16_t x, int16_t y)
{
  if (NULL == img)
    return;
  tft_capas_t c = {
    .color = 0u,
    .n     = 1u,
    .capa  = { { img, x, y, TFT_CAPA_OPACA } }
  };
  tft_capas_dibujar(lcd, &c, x, y, img->ancho, img->alto);
}

bool tft_capas_caracter(ili9341_t *lcd, const tft_capas_t *c,
                        const ili9341_font_t *font, uint8_t escala,
                        ili9341_color_t fg, int16_t x, int16_t y, char ch)
{
  if ((NULL == lcd) || (NULL == c) || (NULL == font) || (0u == escala))
    return false;

  uint16_t w = (uint16_t)(font->width * escala);
  uint16_t h = (uint16_t)(font->height * escala);
  if ((uint32_t)w * h > TFT_CELDA_MAX_PX)
    return false;
  if ((x < 0) || (y < 0) ||
      ((int32_t)x + w > (int32_t)lcd->screen_size.width) ||
      ((int32_t)y + h > (int32_t)lcd->screen_size.height))
    return false;

  tft_capas_componer(c, x, y, w, h, s_celda);

  const uint16_t fg_spi = swap16(fg);
  const uint32_t base = (uint32_t)glyph_index((unsigned char)ch) * font->height;
  for (uint16_t gy = 0u; gy < font->height; ++gy) {
    uint32_t bits = font->glyph[base + gy];
    for (uint16_t gx = 0u; gx < font->width; ++gx) {
      if (0u == ((bits << gx) & 0x8000u))
        continue;
      for (uint16_t sy = 0u; sy < escala; ++sy) {
        uint16_t *d = &s_celda[(uint32_t)(gy * escala + sy) * w + (uint32_t)gx * escala];
        for (uint16_t sx = 0u; sx < escala; ++sx)
          d[sx] = fg_spi;
      }
    }
  }

  tft_draw_buffer(lcd, x, y, w, h, s_celda);
  return true;
}
