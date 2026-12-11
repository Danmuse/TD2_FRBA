/*
 * tft_pant_ajustes.h
 *
 * Contenido de la pantalla USER SETTINGS (la franja de accion del
 * encabezado la pone la maquina de estados con tft_enc_franja):
 *  - contenido (240x240, tft_zonas.h) sobre el fondo menuBackground: el
 *    titulo y una fila por ajuste de la tabla de interfaz.h, con un
 *    recuadro ancho (menuFrame_backgroundBlack, como los del generador:
 *    el borde mezclado sobre el fondo y el interior negro opaco) y,
 *    adentro, el nombre a la izquierda y el valor a la derecha;
 *  - la fila con foco se ve en rojo (nombre y recuadro). Con el foco en
 *    BACK (la franja), ninguna fila tiene foco;
 *  - el valor en edicion parpadea (la maquina de estados alterna visible).
 *
 * Modo retenido, como el generador: la maquina de estados arma la vista y
 * llama a tft_pant_aj_actualizar, que redibuja solo lo que cambio.
 *
 * Geometria (y relativas al contenido: sumar TFT_CONTENIDO_Y = 80):
 *   titulo "USER SETTINGS" 11x18 centrado en y = 2
 *   fila k (0..3): recuadro 216x44 en (12, 30 + 54k); nombre 11x18 en
 *     (26, 43 + 54k), gris (rojo con el foco); valor 11x18 de 6
 *     caracteres, alineado a la derecha, en (148, 43 + 54k)
 * Entran 4 filas: con mas ajustes hay que paginar (_Static_assert en el .c).
 */

#ifndef _TFT_PANT_AJUSTES_H_
#define _TFT_PANT_AJUSTES_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"
#include "interfaz.h"       /* interfaz_ajuste_t, INTERFAZ_AJUSTES */

/* Foco: una fila (0..INTERFAZ_AJUSTES-1) o BACK, en ese orden (lista
 * ciclica) */
#define TFT_AJ_VOLVER     ((uint8_t)INTERFAZ_AJUSTES)
#define TFT_AJ_ELEMENTOS  ((uint8_t)(INTERFAZ_AJUSTES + 1))

typedef struct {
  int32_t valor[INTERFAZ_AJUSTES];   /* los vigentes                    */
  uint8_t foco;      /* fila o TFT_AJ_VOLVER                            */
  bool    editando;  /* la fila con foco esta en edicion                */
  bool    visible;   /* parpadeo: false = valor en edicion oculto       */
} tft_aj_vista_t;

/* Dibuja todo el contenido */
void tft_pant_aj_dibujar(ili9341_t *lcd, const tft_aj_vista_t *v);

/* Redibuja solo lo que cambio desde lo ultimo dibujado */
void tft_pant_aj_actualizar(ili9341_t *lcd, const tft_aj_vista_t *v);

#endif /* _TFT_PANT_AJUSTES_H_ */
