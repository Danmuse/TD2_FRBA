/*
 * tft_image.h
 *
 * Dibujo de imagenes / buffers RGB565 sobre el ILI9341 (driver ardnew HAL).
 *
 * Flujo de trabajo:
 *   1) Convertir la imagen en la PC:   python img2c.py foto.jpg --cover
 *   2) Copiar el img_foto.h generado a Core/Inc
 *   3) En tft_image.c: agregar el #include del nuevo header
 *   4) Aca abajo: agregar un ID nuevo al enum img_id_t
 *   5) En tft_image.c: agregar la entrada a la tabla g_imagenes
 *   6) Dibujar con: tft_show_fullscreen(lcd, IMG_MI_FOTO);
 *
 * Los datos de imagen se almacenan en flash con los bytes ya intercambiados
 * (big-endian), por lo que el DMA transmite directo flash -> SPI sin usar RAM.
 */

#ifndef _TFT_IMAGE_H_
#define _TFT_IMAGE_H_

#include "ili9341.h"

/* Descriptor de imagen: dimensiones + puntero a los datos en flash */
typedef struct {
  uint16_t width;
  uint16_t height;
  const uint16_t *data;   /* RGB565, bytes intercambiados (big-endian) */
} tft_image_t;

/* ------------------------------------------------------------------ */
/* REGISTRO DE IMAGENES                                                */
/* Agrega un ID por cada imagen nueva (antes de IMG_CANTIDAD) y su     */
/* entrada correspondiente en la tabla g_imagenes de tft_image.c.      */
/* ------------------------------------------------------------------ */
typedef enum {
  //IMG_TEST_PATTERN = 0,
  //IMG_LA_COBRA,/* IMG_LOGO, IMG_PORTADA, ... tus imagenes aca */
  IMG_CANTIDAD = 0
} img_id_t;

/*
 * Dibuja un buffer RGB565 (con bytes intercambiados) de w x h pixeles con
 * su esquina superior izquierda en (x, y). El bloque debe entrar completo
 * en pantalla; si se sale de los limites, no dibuja nada.
 * Sirve tanto para imagenes en flash como para buffers dinamicos en RAM
 * (por ejemplo, una franja de grafico que armes en memoria).
 */
void tft_draw_buffer(ili9341_t *lcd, int16_t x, int16_t y,
                     uint16_t w, uint16_t h, const uint16_t *data);

/* Dibuja una imagen (descriptor) con su esquina superior izquierda en (x, y) */
void tft_draw_image(ili9341_t *lcd, int16_t x, int16_t y, const tft_image_t *img);

/*
 * Politica de fondo para tft_show_fullscreen. Regla general: solo hay que
 * limpiar aquello que el dibujo nuevo no va a tapar.
 *
 *  - TFT_FONDO_AUTO:     limpia SOLO si la imagen nueva no alcanza a tapar
 *                        lo que habia antes (recomendado: evita el parpadeo
 *                        del fill innecesario en bucles).
 *  - TFT_FONDO_LIMPIAR:  garantiza fondo negro. Usalo en la primera imagen
 *                        despues de dibujar texto/primitivas con ili9341_gfx
 *                        (esos dibujos no quedan registrados en el rastreo
 *                        del modo AUTO).
 *  - TFT_FONDO_MANTENER: nunca limpia; vos garantizas que no quedan restos.
 */
typedef enum {
  TFT_FONDO_AUTO = 0,
  TFT_FONDO_LIMPIAR,
  TFT_FONDO_MANTENER
} tft_fondo_t;

/*
 * Muestra una imagen registrada, centrada en pantalla, aplicando la
 * politica de fondo indicada. Si la imagen es mas grande que la pantalla,
 * no dibuja nada.
 */
void tft_show_fullscreen(ili9341_t *lcd, img_id_t id, tft_fondo_t fondo);

/* Devuelve el descriptor de una imagen registrada (NULL si el id no existe) */
const tft_image_t *tft_get_image(img_id_t id);

#endif /* _TFT_IMAGE_H_ */
