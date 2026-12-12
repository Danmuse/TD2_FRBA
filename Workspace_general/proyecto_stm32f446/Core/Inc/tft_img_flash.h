/*
 * tft_img_flash.h
 *
 * Imagenes de 240x240 guardadas en la W25Q128 (QUADSPI), con el formato de
 * flash_map.h: cabecera de 36 bytes y datos RGB565 con el byte alto
 * primero, que son los bytes exactos que recibe el ILI9341. Las graba el
 * cargador (proyecto_stm32f446_loadImageToFlash, tandas 1 a 3); este modulo
 * solo lee: nunca escribe ni borra la W25Q128.
 *
 * Slots que usa la interfaz: FMAP_ID_INDUC, FMAP_ID_QMETER y FMAP_ID_SIG
 * (ilustraciones de las secciones), FMAP_ID_SPLASH (arranque) y
 * FMAP_ID_USERSET (ilustracion de USER SETTINGS).
 *
 * Uso (solo desde el bucle principal):
 *   tft_img_flash_iniciar();      una vez, despues de MX_QUADSPI_Init()
 *   if (!tft_img_flash_dibujar(lcd, FMAP_ID_INDUC, 0, y))
 *     ... dibujar el respaldo encima ...
 *
 * Al iniciar se llama a W25Q_Begin y se validan las cabeceras de los cinco
 * slots (id, 240x240, RGB565, largo); el resultado de cada uno sale por
 * USART2 (ver registro.h). Al dibujar se lee de a 4 filas con doble buffer:
 * la QSPI (lectura dual 0x3B, por polling) lee un bloque mientras el DMA del
 * SPI2 manda el anterior. Tarda unos 41 ms, lo que tarda el SPI2 en mandar
 * 115200 bytes a 22,5 MHz. El CRC-32 se calcula al vuelo y se compara con
 * el de la cabecera al final.
 *
 * Un slot queda marcado como malo si la W25Q128 no responde, su cabecera
 * no es valida, una lectura falla o el CRC no coincide (con la imagen ya
 * dibujada: por eso quien llama dibuja el respaldo encima). Desde ahi
 * tft_img_flash_dibujar devuelve false enseguida, sin leer, hasta el
 * proximo tft_img_flash_iniciar (en la practica, el proximo reinicio).
 *
 * En la Nucleo sin modulo W25Q, W25Q_Begin reintenta W25QXX_BEGIN_RETRIES
 * veces (con 10 ms entre intentos) y devuelve W25QXX_UPDATE_ERR: todos los
 * slots quedan malos y siempre se ve el respaldo. Un slot que no entra en
 * la capacidad que informa la memoria (W25Q_GetCapacity) tambien queda
 * malo, sin leerlo.
 */

#ifndef _TFT_IMG_FLASH_H_
#define _TFT_IMG_FLASH_H_

#include <stdbool.h>
#include <stdint.h>

#include "flash_map.h"
#include "ili9341.h"

/* Medidas de las imagenes que lee este modulo */
#define TFT_FLASH_ANCHO          240u
#define TFT_FLASH_ALTO           240u

/* Filas por bloque de lectura: el doble buffer ocupa
 * 2 x 4 x 240 x 2 = 3840 bytes de RAM */
#define TFT_FLASH_FILAS_BLOQUE   4u

typedef enum {
  TFT_FLASH_SIN_LEER = 0,   /* antes de tft_img_flash_iniciar           */
  TFT_FLASH_OK,             /* cabecera valida: se puede dibujar        */
  TFT_FLASH_MALO            /* no se usa: quien llama dibuja el respaldo */
} tft_flash_estado_t;

/* W25Q_Begin y validacion de las cabeceras. Devuelve false si la W25Q128
 * no responde (todos los slots quedan malos). */
bool tft_img_flash_iniciar(void);

/* Estado de un slot (TFT_FLASH_MALO si no es uno de los cinco) */
tft_flash_estado_t tft_img_flash_estado(uint8_t id);

/* Dibuja la imagen del slot 'id' con la esquina superior izquierda en
 * (x, y); tiene que entrar entera en la pantalla. Devuelve true si se
 * dibujo completa y el CRC coincide; false si el slot no se puede usar
 * (no se toca la pantalla) o si fallo durante el dibujo (la pantalla
 * puede quedar con una parte o con datos danados). */
bool tft_img_flash_dibujar(ili9341_t *lcd, uint8_t id, int16_t x, int16_t y);

#endif /* _TFT_IMG_FLASH_H_ */
