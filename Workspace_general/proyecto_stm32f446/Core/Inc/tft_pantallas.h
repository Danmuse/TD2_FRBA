/*
 * tft_pantallas.h
 *
 * Pantallas de la interfaz sin datos propios: splash, menu principal e
 * ilustracion de cada seccion (portrait 240x320). Las de medicion y la
 * del generador estan en tft_pant_medicion y tft_pant_generador.
 *
 * Zonas comunes (tft_zonas.h): franja superior (tft_encabezado),
 * contenido de 240x240 desde y = TFT_CONTENIDO_Y y linea de ayuda
 * (tft_ayuda): franja 0..49, contenido 50..289 y ayuda 290..319.
 *
 * Solo dibujan: no leen pines ni el tick. Se llaman desde el bucle
 * principal (maquina de estados), nunca desde una ISR.
 */

#ifndef _TFT_PANTALLAS_H_
#define _TFT_PANTALLAS_H_

#include <stdint.h>

#include "ili9341.h"
#include "tft_image.h"
#include "tft_zonas.h"

/* Secciones, en el orden del menu */
typedef enum {
  TFT_SECCION_INDUCTANCIA = 0,
  TFT_SECCION_GENERADOR,
  TFT_SECCION_CALIDAD,
  TFT_SECCIONES
} tft_seccion_t;

/* Splash: la imagen FMAP_ID_SPLASH de la W25Q128 (240x240 en (0,40))
 * sobre negro, sin franja ni ayuda. Si no se puede leer (ver
 * tft_img_flash.h), el respaldo: el fondo del menu con "InducQGen" y
 * "v3.0" en dos lineas 16x26 centradas. */
void tft_pant_splash(ili9341_t *lcd);

/* Menu, como en el prototipo (displayMenu): fondo y marco (capas), con el
 * interior del marco liso en TFT_COLOR_MENU_INTERIOR (el
 * MENU_FRAME_BACKGROUND_COLOR del prototipo) y solo la opcion actual
 * adentro, centrada en dos lineas (INDUCTANCE / METER, SIGNAL /
 * GENERATOR, QUALITY / METER) en TFT_COLOR_TEXTO. Solo el
 * contenido (sin franja ni ayuda). tft_pant_menu_seleccion cambia de
 * opcion redibujando solo las lineas de texto, dentro del marco: cada
 * pixel se escribe una vez (sin parpadeo). */
void tft_pant_menu(ili9341_t *lcd, uint8_t seleccion);
void tft_pant_menu_seleccion(ili9341_t *lcd, uint8_t seleccion);

/* Ilustracion de la seccion: la imagen de la W25Q128 (FMAP_ID_INDUC,
 * FMAP_ID_SIG o FMAP_ID_QMETER, 240x240, todo el contenido) y la zona de
 * la ayuda con el separador y sin texto (el pulsador no hace nada). Sin la
 * franja. Si la imagen no se puede leer, el respaldo: el fondo del menu
 * con el nombre de la seccion en dos lineas, como en el menu. */
void tft_pant_ilustracion(ili9341_t *lcd, tft_seccion_t seccion);

/* Fondo de imagen compartido por el menu (con marco) y el generador */
const tft_imagen_pal_t *tft_pant_fondo(void);

#endif /* _TFT_PANTALLAS_H_ */
