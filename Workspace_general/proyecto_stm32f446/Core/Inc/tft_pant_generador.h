/*
 * tft_pant_generador.h
 *
 * Contenido de la pantalla del generador de senales (la franja de accion
 * del encabezado la pone la maquina de estados con tft_enc_franja):
 *  - contenido (240x240, tft_zonas.h) sobre el fondo menuBackground: cinco campos
 *    con su rotulo y, debajo, un recuadro (menuFrame_backgroundBlack: el
 *    borde, con su brillo, mezclado sobre el fondo y el interior negro
 *    opaco, capa TFT_CAPA_RECUADRO) con el valor:
 *        AMPLITUDE  | OFFSET
 *        SIG. TYPE  | MULTIPLIER
 *              FREQUENCY
 *  - el recuadro con foco se ve en rojo (rotulo y recuadro; la misma
 *    imagen con la paleta roja). Con el foco en TURN ON o BACK (la franja)
 *    o con la salida encendida, ningun recuadro tiene foco;
 *  - el valor en edicion parpadea (la maquina de estados alterna visible).
 *
 * Modo retenido: la maquina de estados arma la vista y llama a
 * tft_pant_gen_actualizar; el modulo compara con lo ultimo dibujado y
 * redibuja solo lo que cambio.
 *
 * Geometria (campo: rotulo; recuadro; valor), y relativas al contenido
 * (sumar TFT_CONTENIDO_Y = 80):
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
#include "interfaz.h"       /* interfaz_gen_config_t */

/* Elementos que pueden tener el foco, en el orden en que se recorren
 * (lista ciclica) */
typedef enum {
  TFT_GEN_ENCENDER = 0,     /* franja: PRESS TO TURN ON                  */
  TFT_GEN_VOLVER,           /* franja: PRESS TO BACK                     */
  TFT_GEN_AMPLITUD,
  TFT_GEN_OFFSET,
  TFT_GEN_FORMA,
  TFT_GEN_MULTIPLICADOR,
  TFT_GEN_FRECUENCIA,
  TFT_GEN_ELEMENTOS
} tft_gen_elemento_t;

typedef struct {
  interfaz_gen_config_t cfg;
  uint8_t exponente;     /* MULTIPLIER x10^0..x10^5: el paso de FREQUENCY
                            (solo de la interfaz)                       */
  bool    encendido;     /* ningun recuadro con foco                    */
  uint8_t foco;          /* tft_gen_elemento_t                          */
  bool    editando;      /* el campo con foco esta en edicion           */
  bool    visible;       /* parpadeo: false = valor en edicion oculto   */
} tft_gen_vista_t;

/* Dibuja todo el contenido */
void tft_pant_gen_dibujar(ili9341_t *lcd, const tft_gen_vista_t *v);

/* Redibuja solo lo que cambio desde lo ultimo dibujado */
void tft_pant_gen_actualizar(ili9341_t *lcd, const tft_gen_vista_t *v);

/* "SINE", "SQUARE", "TRIANGLE" ("?" si no existe) */
const char *tft_pant_gen_nombre_forma(interfaz_gen_forma_t forma);

#endif /* _TFT_PANT_GENERADOR_H_ */
