/*
 * tft_encabezado.h
 *
 * Franja superior de 240x50, en todas las pantallas salvo el splash:
 *   - a la izquierda, el logo ELECTRO QSL (196x33 en (4,8)) o, en el
 *     generador, un texto (11x18, hasta 17 caracteres en (8,16));
 *   - separador vertical en x = 204;
 *   - a la derecha, el icono de bateria (26x14 en (210,18)): 4 barras
 *     segun el nivel, en rojo con 0 barras, y solo el rayo mientras carga.
 * Linea de 2 px al pie (y = 48).
 *
 * El icono se arma en RAM con primitivas propias (tft_enc_icono_bateria,
 * pura) y se envia de una vez: no parpadea.
 */

#ifndef _TFT_ENCABEZADO_H_
#define _TFT_ENCABEZADO_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"

#define TFT_ENC_ALTO        50u
#define TFT_ENC_TEXTO_MAX   17u     /* "PRESS TO TURN OFF" */

#define TFT_BAT_X           210u
#define TFT_BAT_Y           18u
#define TFT_BAT_ANCHO       26u     /* cuerpo 24 + borne 2 */
#define TFT_BAT_ALTO        14u

/* Dibuja la franja completa. texto == NULL: logo; si no, ese texto. */
void tft_enc_dibujar(ili9341_t *lcd, const char *texto, uint16_t color_texto,
                     uint8_t nivel, bool cargando);

/* Cambia el texto de la franja (solo las celdas que cambian) */
void tft_enc_texto(ili9341_t *lcd, const char *texto, uint16_t color_texto);

/* Redibuja el icono de bateria */
void tft_enc_bateria(ili9341_t *lcd, uint8_t nivel, bool cargando);

/* Arma el icono en buf (TFT_BAT_ANCHO x TFT_BAT_ALTO, bytes del SPI).
 * Pura: sirve para los tests. */
void tft_enc_icono_bateria(uint16_t *buf, uint8_t nivel, bool cargando, uint16_t fondo);

/* Color del fondo de la franja (el de la esquina del logo) */
uint16_t tft_enc_color_fondo(void);

#endif /* _TFT_ENCABEZADO_H_ */
