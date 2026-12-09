/*
 * tft_pant_generador.h
 *
 * Pantalla del generador de senales:
 *  - franja superior: en lugar del logo, "PRESS TO TURN ON" (apagado) o
 *    "PRESS TO TURN OFF" (encendido), o el aviso "TURN OFF FIRST"; la
 *    bateria se mantiene;
 *  - contenido (240x240, tft_zonas.h) sobre el fondo menuBackground: cinco campos
 *    con su rotulo y, debajo, un recuadro (menuFrame_backgroundBlack: el
 *    borde, con su brillo, mezclado sobre el fondo y el interior negro
 *    opaco, capa TFT_CAPA_RECUADRO) con el valor:
 *        AMPLITUDE  | OFFSET
 *        SIG. TYPE  | MULTIPLIER
 *              FREQUENCY
 *  - el elemento con foco se ve en rojo (rotulo y recuadro, o la franja);
 *    el recuadro rojo es la misma imagen con la paleta roja;
 *  - el valor en edicion parpadea (la maquina de estados alterna visible).
 *
 * Modo retenido: la maquina de estados arma la vista y llama a
 * tft_pant_gen_actualizar; el modulo compara con lo ultimo dibujado y
 * redibuja solo lo que cambio.
 *
 * Geometria (campo: rotulo; recuadro; valor), y relativas al contenido
 * (sumar TFT_CONTENIDO_Y, 50 con la ayuda de 30 px):
 *   AMPLITUDE  (10,6);   112x44 en (4,26);    8 car. 11x18 en (16,39)
 *   OFFSET     (147,6);  112x44 en (124,26);  6 car. 11x18 en (147,39)
 *   SIG. TYPE  (10,76);  112x44 en (4,96);    8 car. 11x18 en (16,109)
 *   MULTIPLIER (125,76); 112x44 en (124,96);  "x10" en (160,109) y el
 *                                             exponente 7x10 en (193,106)
 *   FREQUENCY  (70,146); 216x44 en (12,166);  10 car. 16x26 en (40,175)
 */

#ifndef _TFT_PANT_GENERADOR_H_
#define _TFT_PANT_GENERADOR_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"
#include "srv_generador.h"

/* Elementos que pueden tener el foco, en el orden en que se recorren */
typedef enum {
  TFT_GEN_FRANJA = 0,
  TFT_GEN_AMPLITUD,
  TFT_GEN_OFFSET,
  TFT_GEN_FORMA,
  TFT_GEN_MULTIPLICADOR,
  TFT_GEN_FRECUENCIA,
  TFT_GEN_ELEMENTOS
} tft_gen_elemento_t;

typedef struct {
  srv_gen_config_t cfg;
  bool    encendido;
  uint8_t foco;          /* tft_gen_elemento_t                         */
  bool    editando;      /* el campo con foco esta en edicion           */
  bool    visible;       /* parpadeo: false = valor en edicion oculto   */
  bool    aviso;         /* "TURN OFF FIRST" en la franja               */
} tft_gen_vista_t;

/* Dibuja todo (franja incluida; la ayuda no) */
void tft_pant_gen_dibujar(ili9341_t *lcd, const tft_gen_vista_t *v, uint8_t nivel_bat, bool cargando);

/* Redibuja solo lo que cambio desde lo ultimo dibujado */
void tft_pant_gen_actualizar(ili9341_t *lcd, const tft_gen_vista_t *v);

/* Texto de la franja para la vista (para la pantalla y los tests) */
const char *tft_pant_gen_texto_franja(const tft_gen_vista_t *v);

#endif /* _TFT_PANT_GENERADOR_H_ */
