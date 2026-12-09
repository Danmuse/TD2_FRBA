/*
 * tft_encabezado.h
 *
 * Franja superior de 240 x TFT_ENC_ALTO (tft_zonas.h: 50 con la ayuda de
 * 30), en todas las pantallas salvo el splash:
 *   - a la izquierda, el logo ELECTRO QSL (196x33 en x = 4) o, en el
 *     generador, un texto (11x18, hasta 17 caracteres en x = 8);
 *   - separador vertical de 30 px en x = 204;
 *   - a la derecha, el icono de bateria (26x14 en x = 210): 4 barras
 *     segun el nivel, en rojo con 0 barras, y solo el rayo mientras carga.
 * Linea de 2 px al pie (y = TFT_ENC_ALTO - 2); lo demas va centrado en
 * vertical en la franja (con 50 px: logo en y = 8, texto en 16, separador
 * en 10 y bateria en 18, como antes).
 *
 * El icono se arma en RAM con primitivas propias (tft_enc_icono_bateria,
 * pura) y se envia de una vez: no parpadea.
 */

#ifndef _TFT_ENCABEZADO_H_
#define _TFT_ENCABEZADO_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"
#include "tft_zonas.h"      /* TFT_ENC_ALTO */

#define TFT_ENC_LINEA_Y     (TFT_ENC_ALTO - 2u)
/* y que centra en la franja algo de alto h */
#define TFT_ENC_CENTRADO_Y(h)  ((TFT_ENC_ALTO - (h)) / 2u)

#define TFT_ENC_TEXTO_MAX   17u     /* "PRESS TO TURN OFF" */
#define TFT_ENC_TEXTO_X     8u
#define TFT_ENC_TEXTO_Y     TFT_ENC_CENTRADO_Y(18u)   /* fuente 11x18 */

#define TFT_BAT_X           210u
#define TFT_BAT_ANCHO       26u     /* cuerpo 24 + borne 2 */
#define TFT_BAT_ALTO        14u
#define TFT_BAT_Y           TFT_ENC_CENTRADO_Y(TFT_BAT_ALTO)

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
