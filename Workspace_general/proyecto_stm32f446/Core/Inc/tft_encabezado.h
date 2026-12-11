/*
 * tft_encabezado.h
 *
 * Encabezado de 240x80 (y = 0..79, TFT_ENC_ALTO), igual en todas las
 * pantallas. Fondo gris TFT_COLOR_ENC_FONDO (el de las tiras pixlr*) y una
 * linea de 2 px al pie (y = 78). La tira de 33 px de las pixlr va centrada
 * en y = 23..55; todo se ubica como en ella:
 *
 *   izquierda (x 0..191):
 *     - logo ELECTRO QSL de 189x30 en (3, 25), con el separador en sus
 *       ultimas columnas (x 188..191): splash, menu e ilustraciones;
 *     - o la FRANJA de accion (secciones): texto 11x18 de hasta 17
 *       caracteres centrado en x 0..186, y = 31, y el separador solo.
 *   columna derecha (x 192..239), lo decide el ciclo del encabezado:
 *     - la bateria: imagen de 37x23 en (198, 28) (0..4 barras o el rayo);
 *     - o la temperatura en el mismo lugar: "Temp" arriba (y = 28) y el
 *       numero abajo (y = 41), en 7x10, centrados (x = 202).
 *
 * Cada funcion dibuja solo su parte; lo demas queda como estaba (las
 * pantallas nunca dibujan en 0..79). Cada pixel se escribe una vez por
 * cambio: no parpadea. Solo desde el bucle principal.
 */

#ifndef _TFT_ENCABEZADO_H_
#define _TFT_ENCABEZADO_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ili9341.h"
#include "tft_zonas.h"      /* TFT_ENC_ALTO */

#define TFT_ENC_LINEA_Y      (TFT_ENC_ALTO - 2u)     /* 78 */
#define TFT_ENC_TIRA_Y       23u    /* fila 0 de la tira de 33 px de las pixlr */

#define TFT_ENC_LOGO_X       3u     /* recorte x 3..191, y 2..31 de la tira */
#define TFT_ENC_LOGO_Y       (TFT_ENC_TIRA_Y + 2u)    /* 25 */
#define TFT_ENC_LOGO_ALTO    30u
#define TFT_ENC_SEP_X        188u   /* separador: x 188..191 */
#define TFT_ENC_SEP_ANCHO    4u
#define TFT_ENC_IZQ_ANCHO    192u   /* logo o franja: x 0..191 */

#define TFT_ENC_TEXTO_MAX    17u    /* "PRESS TO TURN OFF" (187 px) */
#define TFT_ENC_TEXTO_X      0u
#define TFT_ENC_TEXTO_Y      (TFT_ENC_TIRA_Y + 8u)    /* 31: 11x18 centrado en la tira */

#define TFT_ENC_BAT_X        198u   /* recorte x 198..234, y 5..27 de la tira */
#define TFT_ENC_BAT_Y        (TFT_ENC_TIRA_Y + 5u)    /* 28 */
#define TFT_ENC_BAT_ANCHO    37u
#define TFT_ENC_BAT_ALTO     23u

#define TFT_ENC_TEMP_X       202u   /* 4 caracteres 7x10 (28 px) en la bateria */
#define TFT_ENC_TEMP_Y1      TFT_ENC_BAT_Y            /* "Temp" */
#define TFT_ENC_TEMP_Y2      (TFT_ENC_BAT_Y + 13u)    /* "23.5" (termina con la bateria) */
#define TFT_ENC_TEMP_LARGO   4u

/* Fondo y linea de todo el encabezado (sin logo, franja ni columna). Una
 * vez, al arrancar la interfaz. */
void tft_enc_iniciar(ili9341_t *lcd);

/* Izquierda: el logo */
void tft_enc_logo(ili9341_t *lcd);

/* Izquierda: la franja de accion con ese texto y color. Si estaba el logo,
 * lo borra y deja el separador; si ya estaba la franja, cambia solo los
 * caracteres que cambian. */
void tft_enc_franja(ili9341_t *lcd, const char *texto, uint16_t color);

/* Columna: la bateria (nivel 0..4; mas de 4 se toma como 4) o, si esta
 * cargando, el rayo */
void tft_enc_bateria(ili9341_t *lcd, uint8_t nivel, bool cargando);

/* Columna vacia (sin lecturas de la bateria todavia) */
void tft_enc_sin_columna(ili9341_t *lcd);

/* Columna: la temperatura (numero de tft_enc_temp_texto; en rojo por
 * encima de INTERFAZ_TEMP_ALARMA_C). Si ya estaba, cambia solo lo que
 * cambia. */
void tft_enc_temperatura(ili9341_t *lcd, float celsius);

/* Numero de la temperatura (puro, para los tests): un decimal de -9.9 a
 * 99.9 ("23.5", "-0.4"); fuera de eso, entero ("105", "-40"); NaN o
 * infinito, "--.-". dst de al menos 6 bytes. */
void tft_enc_temp_texto(char *dst, size_t n, float celsius);

#endif /* _TFT_ENCABEZADO_H_ */
