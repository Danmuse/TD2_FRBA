/*
 * tft_image.h
 *
 * Dibujo de imagenes / buffers sobre el ILI9341 (driver ardnew HAL).
 *
 * Dos formatos:
 *
 * 1) RGB565 (tft_image_t), 2 bytes por pixel, con los bytes ya
 *    intercambiados (big-endian): el DMA transmite directo flash -> SPI.
 *      1) Convertir la imagen en la PC:   python img2c.py foto.jpg --cover
 *      2) Copiar el img_foto.h generado a Core/Inc
 *      3) En tft_image.c: agregar el #include del nuevo header
 *      4) Aca abajo: agregar un ID nuevo al enum img_id_t
 *      5) En tft_image.c: agregar la entrada a la tabla g_imagenes
 *      6) Dibujar con: tft_show_fullscreen(lcd, IMG_MI_FOTO, TFT_FONDO_AUTO);
 *
 * 2) Paleta de 8 bits (tft_imagen_pal_t): 256 colores RGB565 (bytes en el
 *    orden del SPI) + 1 byte por pixel. Se decodifica por lineas a un
 *    buffer en RAM y se envia por DMA, con doble buffer (mientras sale un
 *    bloque se arma el siguiente). Ocupa la mitad que RGB565.
 *      1) python Core/Tools/img2c.py <original> --paleta ... (ver img2c.py;
 *         "img2c.py --todas" regenera todas las de la interfaz)
 *      2) En tft_image.c: #include del header y entrada en s_img_pal
 *      3) Aca abajo: ID nuevo en img_pal_id_t
 *    Una imagen es una lista de piezas (rectangulos de indices); lo que no
 *    cubre ninguna pieza es negro. Las capas para mezclar (marcos, con
 *    "img2c.py --capa --piezas") no guardan su negro, que es transparente.
 *    La version roja de un marco usa los mismos indices con otra paleta.
 *    Un marco puede traer su interior ("img2c.py --interior"): un tramo
 *    de columnas por fila, lo que encierra el borde (ver TFT_CAPA_RECUADRO).
 *
 * Capas (tft_capas_t): un fondo se arma en tiempo de ejecucion apilando
 * imagenes con paleta sobre un color liso. Una capa opaca reemplaza lo de
 * abajo; una capa de mezcla hace  fondo * (1 - m) + color,  con m = canal
 * maximo del color de la capa (el negro no cambia nada: brillo de neon
 * sobre negro). Una capa de recuadro mezcla igual, pero antes tapa el
 * interior del marco con el color liso: el borde brilla sobre el fondo y
 * adentro queda liso y opaco. Asi un mismo fondo se comparte entre
 * pantallas y el texto se compone sobre la imagen: cada celda se arma en
 * RAM con los pixeles del fondo y el glifo encima (sin rectangulos de
 * color).
 *
 * Origen de los datos: TODO acceso a los pixeles, a la paleta y al
 * interior de una imagen con paleta pasa por tft_img_leer_indices,
 * tft_img_leer_paleta y tft_img_leer_interior. Hoy leen de la flash
 * interna; cuando las imagenes pasen a la W25Q128 solo cambian esas
 * funciones (y los descriptores), no las pantallas.
 */

#ifndef _TFT_IMAGE_H_
#define _TFT_IMAGE_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"
#include "ili9341_font.h"
#include "ili9341_gfx.h"

/* ================================================================== */
/* RGB565                                                              */
/* ================================================================== */

/* Descriptor de imagen: dimensiones + puntero a los datos en flash */
typedef struct {
  uint16_t width;
  uint16_t height;
  const uint16_t *data;   /* RGB565, bytes intercambiados (big-endian) */
} tft_image_t;

/* ------------------------------------------------------------------ */
/* REGISTRO DE IMAGENES RGB565                                         */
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

/* ================================================================== */
/* PALETA DE 8 BITS                                                    */
/* ================================================================== */

/* Una pieza: rectangulo de indices dentro de la imagen */
typedef struct {
  uint16_t ancho;
  uint16_t alto;
  int16_t  dx;              /* posicion de la pieza dentro de la imagen */
  int16_t  dy;
  const uint8_t *indices;   /* ancho * alto bytes, fila por fila         */
} tft_pieza_t;

/* Tramo de una fila: columnas [x0, x1) de la imagen (x0 == x1: vacio) */
typedef struct {
  uint8_t x0;
  uint8_t x1;
} tft_tramo_t;

typedef struct {
  uint16_t ancho;           /* tamano logico de la imagen                */
  uint16_t alto;
  const uint16_t *paleta;   /* 256 colores RGB565, bytes del SPI         */
  uint8_t  n_piezas;
  const tft_pieza_t *piezas;
  const tft_tramo_t *interior;   /* marcos: un tramo por fila (alto), lo
                                    que encierra el borde; NULL: no tiene */
} tft_imagen_pal_t;

/* ------------------------------------------------------------------ */
/* REGISTRO DE IMAGENES CON PALETA (mismo orden que s_img_pal)         */
/* ------------------------------------------------------------------ */
/* El splash y las ilustraciones (240x240) no estan aca: se leen de la
 * W25Q128 (ver tft_img_flash.h). */
typedef enum {
  IMG_LOGO = 0,             /* 189x30, ELECTRO QSL con el separador      */
  IMG_BAT_0,                /* 37x23, bateria vacia (pixlrEmpty)         */
  IMG_BAT_1,                /* una barra (pixlrRed)                      */
  IMG_BAT_2,                /* dos barras (pixlrOrange)                  */
  IMG_BAT_3,                /* tres barras (pixlrYellow)                 */
  IMG_BAT_4,                /* cuatro barras (pixlrGreen)                */
  IMG_BAT_CARGANDO,         /* rayo (pixlrCharging)                      */
  IMG_MENU_FONDO,           /* 240x240, fondo del menu y del generador   */
  IMG_MENU_MARCO,           /* 234x141, capa (4 piezas), con interior    */
  IMG_CAJA_CHICA,           /* 112x44, capa (4 piezas), con interior     */
  IMG_CAJA_CHICA_ROJA,
  IMG_CAJA_ANCHA,           /* 216x44, capa (4 piezas), con interior     */
  IMG_CAJA_ANCHA_ROJA,
  IMG_PAL_CANTIDAD
} img_pal_id_t;

/* Descriptor de una imagen registrada (NULL si el id no existe) */
const tft_imagen_pal_t *tft_img_pal(img_pal_id_t id);

/*
 * Origen de los datos. tft_img_leer_indices devuelve n indices de la fila
 * y de la pieza, desde la columna x (coordenadas de la pieza); el puntero
 * vale hasta la proxima lectura. La version con W25Q128 leera a buffers
 * internos (uno para la paleta y otro para los indices).
 */
const uint16_t *tft_img_leer_paleta(const tft_imagen_pal_t *img);
const uint8_t *tft_img_leer_indices(const tft_imagen_pal_t *img, uint8_t pieza,
                                    uint16_t x, uint16_t y, uint16_t n);
/* Tramo interior de la fila y (0 <= y < alto) de una imagen con interior */
const tft_tramo_t *tft_img_leer_interior(const tft_imagen_pal_t *img, uint16_t y);

/* Color RGB565 nativo del pixel (x, y) de la imagen; negro fuera de las
 * piezas o de la imagen */
ili9341_color_t tft_img_pixel(const tft_imagen_pal_t *img, int16_t x, int16_t y);

/* ------------------------------------------------------------------ */
/* CAPAS                                                               */
/* ------------------------------------------------------------------ */

typedef enum {
  TFT_CAPA_OPACA = 0,       /* reemplaza lo de abajo                     */
  TFT_CAPA_MEZCLA,          /* fondo * (1 - m) + color (negro = nada)    */
  TFT_CAPA_RECUADRO         /* el interior de la imagen tapa lo de abajo
                               con el color liso de las capas; despues,
                               mezcla (sin interior: como MEZCLA)        */
} tft_modo_capa_t;

typedef struct {
  const tft_imagen_pal_t *img;   /* NULL = capa apagada                  */
  int16_t x;                     /* esquina de la imagen en pantalla     */
  int16_t y;
  tft_modo_capa_t modo;
  uint16_t alto;                 /* 0 (o menos que la imagen): el de la
                                    imagen; mas: la fila del medio de la
                                    imagen (alto / 2) se repite, con su
                                    tramo interior, y arriba y abajo
                                    quedan iguales (recuadros estirables) */
} tft_capa_t;

#define TFT_CAPAS_MAX  8u

typedef struct {
  ili9341_color_t color;         /* RGB565 nativo donde no hay capas, y
                                    el interior de las capas RECUADRO    */
  uint8_t n;                     /* capas en uso, se aplican en orden    */
  tft_capa_t capa[TFT_CAPAS_MAX];
} tft_capas_t;

/* Mezcla de una capa sobre un fondo, RGB565 nativo (expuesta para tests) */
uint16_t tft_mezclar565(uint16_t fondo, uint16_t capa);

/* Compone el rectangulo (x, y, w, h) de pantalla en dst (w * h pixeles,
 * bytes del SPI, fila por fila). No toca el display. */
void tft_capas_componer(const tft_capas_t *c, int16_t x, int16_t y,
                        uint16_t w, uint16_t h, uint16_t *dst);

/* Dibuja el rectangulo (x, y, w, h) de las capas, recortado a la pantalla
 * (recorte por rectangulo: sirve para redibujar solo una zona). */
void tft_capas_dibujar(ili9341_t *lcd, const tft_capas_t *c, int16_t x, int16_t y,
                       uint16_t w, uint16_t h);

/* Dibuja una imagen con paleta, opaca, con su esquina en (x, y),
 * recortada a la pantalla */
void tft_img_dibujar(ili9341_t *lcd, const tft_imagen_pal_t *img, int16_t x, int16_t y);

/*
 * Texto sobre capas: arma en RAM una celda de (ancho * escala) x
 * (alto * escala) con el fondo compuesto y el glifo encima en fg, y la
 * envia. La celda tiene que entrar COMPLETA en pantalla y en el buffer
 * (TFT_CELDA_MAX_PX: hasta 16x26 escalada x2); si no, no dibuja nada y
 * devuelve false.
 */
#define TFT_CELDA_MAX_PX  (32u * 52u)

bool tft_capas_caracter(ili9341_t *lcd, const tft_capas_t *c,
                        const ili9341_font_t *font, uint8_t escala,
                        ili9341_color_t fg, int16_t x, int16_t y, char ch);

#endif /* _TFT_IMAGE_H_ */
