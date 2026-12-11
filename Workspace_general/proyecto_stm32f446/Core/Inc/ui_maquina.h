/*
 * ui_maquina.h
 *
 * La interfaz como objeto activo del framework de la materia, con dos
 * maquinas de estados (StateMachine_t) en el mismo objeto activo; cada
 * evento va a la que le corresponde:
 *
 *  A) la pantalla (encoder: GIRO+ = horario, GIRO- = antihorario):
 *
 *   SPLASH --1 s--> MENU --PULSAR--> ILUSTRACION --1 s--> la seccion
 *                   GIRO: opcion (ciclica;        (el encoder no hace nada
 *                   USER SETTINGS solo con         en el splash ni aca)
 *                   UI_MENU_AJUSTES)
 *   MED_ESPERA     foco MEASURE / BACK (GIRO alterna); PULSAR en MEASURE:
 *                  iniciar() -> MED_MIDIENDO (false: queda y lo registra);
 *                  en BACK -> MENU
 *   MED_MIDIENDO   MEASURING..., el encoder no hace nada; progreso, resultado
 *                  o error -> MED_ESPERA; 30 s sin fin: detener(),
 *                  "NO RESPONSE" -> MED_ESPERA
 *   GEN_NAVEGANDO  foco ciclico TURN ON -> BACK -> AMPLITUDE -> OFFSET ->
 *                  SIG. TYPE -> MULTIPLIER -> FREQUENCY; PULSAR: encender()
 *                  -> GEN_ENCENDIDO, BACK -> MENU, recuadro -> GEN_EDITANDO
 *   GEN_EDITANDO   el valor titila; GIRO lo cambia; PULSAR: aplicar() (salvo
 *                  MULTIPLIER; false: vuelve a la ultima aplicada) ->
 *                  GEN_NAVEGANDO
 *   GEN_ENCENDIDO  PRESS TO TURN OFF, foco trabado; PULSAR: apagar() ->
 *                  GEN_NAVEGANDO (false: queda)
 *   interfaz_gen_estado() del modulo lleva a GEN_ENCENDIDO o GEN_NAVEGANDO.
 *   AJ_NAVEGANDO   foco ciclico: un ajuste por fila -> BACK; PULSAR: BACK
 *                  -> MENU, fila -> AJ_EDITANDO
 *   AJ_EDITANDO    el valor titila; GIRO lo cambia (frenado en sus limites)
 *                  y lo aplica en vivo (false: queda el anterior); PULSAR
 *                  -> AJ_NAVEGANDO
 *   EV_AJUSTE (interfaz_ajuste_poner de un modulo) se aplica en cualquier
 *   pantalla; en USER SETTINGS ademas se redibuja.
 *
 *  B) el encabezado: ENC_BATERIA (3 s) <-> ENC_TEMPERATURA (1 s), solo si
 *     hay una temperatura de menos de INTERFAZ_TEMP_VIGENCIA_MS; si no,
 *     queda la bateria.
 *
 * Los datos llegan por la API (interfaz.h): los setters los guardan en
 * buzones y avisan con un evento (interfaz_interno.h). Las entradas salen
 * del muestreo de 1 ms (ui_entrada) y de interfaz_entrada().
 */

#ifndef _UI_MAQUINA_H_
#define _UI_MAQUINA_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"
#include "tft_pant_ajustes.h"
#include "tft_pant_generador.h"
#include "tft_pant_medicion.h"

/* Arranca el objeto activo, conecta la API y dibuja el encabezado y el
 * splash. lcd puede ser NULL (la logica funciona igual, sin dibujar).
 * Desde el bucle principal (app_iniciar). */
void ui_maquina_iniciar(ili9341_t *lcd);

/* Despacha todos los eventos pendientes de la interfaz. app_tick lo llama
 * despues de cada TimeEvent_run_iteration (una vez por ms). Solo desde el
 * bucle principal. */
void ui_maquina_despachar(void);

/* --- Consulta (tests y diagnostico) --- */
typedef enum {
  UI_EST_SPLASH = 0,
  UI_EST_MENU,
  UI_EST_ILUSTRACION,
  UI_EST_MED_ESPERA,
  UI_EST_MED_MIDIENDO,
  UI_EST_GEN_NAVEGANDO,
  UI_EST_GEN_EDITANDO,
  UI_EST_GEN_ENCENDIDO,
  UI_EST_AJ_NAVEGANDO,
  UI_EST_AJ_EDITANDO,
  UI_EST_OTRO
} ui_estado_t;

typedef enum {
  UI_ENC_BATERIA = 0,
  UI_ENC_TEMPERATURA,
  UI_ENC_OTRO
} ui_enc_estado_t;

typedef struct {
  ui_estado_t      estado;
  ui_enc_estado_t  encabezado;
  uint8_t          opcion;        /* menu (tft_seccion_t)                  */
  uint8_t          seccion;       /* la elegida (tft_seccion_t)            */
  tft_med_modo_t   med_modo;
  bool             med_volver;    /* foco en PRESS TO BACK                 */
  tft_med_estado_t med_estado;    /* lo que muestra la linea de estado     */
  uint8_t          med_progreso;
  tft_gen_vista_t  gen;           /* vista del generador                   */
  tft_aj_vista_t   aj;            /* vista de los ajustes                  */
  const char      *franja;        /* texto de la franja (NULL: el logo)    */
  uint16_t         franja_color;
  bool             bat_hay;       /* llego alguna lectura de la bateria    */
  uint8_t          bat_nivel;     /* nivel mostrado                        */
  bool             bat_cargando;
  uint32_t         descartadas;   /* entradas sin lugar en la cola         */
} ui_maquina_info_t;

void ui_maquina_info(ui_maquina_info_t *info);

#endif /* _UI_MAQUINA_H_ */
