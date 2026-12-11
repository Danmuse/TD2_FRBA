/*
 * interfaz_interno.h
 *
 * Lo que comparten interfaz.c (los datos de la API: buzones y
 * operaciones registradas) y ui_maquina.c (el objeto activo que los
 * muestra). NO es API publica: los modulos usan solo interfaz.h.
 *
 * Cada tipo de dato tiene un buzon con el ultimo valor y una marca de
 * "hay un evento en la cola". El setter guarda el valor y, si no hay un
 * evento de ese tipo en la cola, lo encola. Al sacar el evento de la cola
 * (interfaz_evento_sacado, antes de despacharlo) se baja la marca, aunque
 * el estado actual lo ignore; el estado toma el valor con *_tomar. Todo
 * en secciones criticas (PRIMASK guardado y restaurado).
 *
 * Cola de la interfaz: las entradas (encoder, pulsador, terminal e
 * interfaz_entrada) no pueden ocupar los ultimos UI_COLA_RESERVA lugares,
 * que quedan para los TimeEvent y los datos (a lo sumo uno por tipo): asi
 * un TimeEvent nunca encuentra la cola llena (el framework haria
 * assert_param) y un dato nunca se pierde.
 */

#ifndef _INTERFAZ_INTERNO_H_
#define _INTERFAZ_INTERNO_H_

#include <stdbool.h>
#include <stdint.h>

#include "activeobject.h"
#include "interfaz.h"

/*
 * Conecta los setters con el objeto activo de la interfaz (desde aca
 * avisan con eventos) y deja todo en el estado inicial: sin datos, sin
 * medicion en curso, generador apagado con gen_inicial como vigente y los
 * ajustes en sus valores iniciales, sin pendientes (no llama a las
 * funciones registradas). ao = NULL desconecta (los setters devuelven
 * false). Las operaciones registradas se conservan.
 */
void interfaz_conectar(ActiveObject_t *ao, const interfaz_gen_config_t *gen_inicial);

/* Baja la marca del tipo de dato de e (si e es un evento de datos) */
void interfaz_evento_sacado(Event_t e);

/* Entradas descartadas desde que se conecto (cola sin lugar) */
uint32_t interfaz_entradas_descartadas(void);

/* ---- medicion ---- */
typedef enum {
  INTERFAZ_MED_NADA = 0,
  INTERFAZ_MED_PROGRESO,
  INTERFAZ_MED_RESULTADO,
  INTERFAZ_MED_ERROR
} interfaz_med_dato_t;

typedef struct {
  interfaz_med_dato_t      tipo;
  uint8_t                  progreso;     /* INTERFAZ_MED_PROGRESO  */
  interfaz_med_resultado_t resultado;    /* INTERFAZ_MED_RESULTADO */
  interfaz_med_error_t     error;        /* INTERFAZ_MED_ERROR     */
} interfaz_med_lectura_t;

const interfaz_med_ops_t *interfaz_med_ops(void);
/* Marca (true) o desmarca la medicion en curso. Las dos vacian el buzon.
 * Solo con la marca puesta los setters de la medicion aceptan. */
void interfaz_med_en_curso(bool en_curso);
/* Toma lo pendiente (el fin, resultado o error, tiene prioridad sobre el
 * progreso) y vacia el buzon del progreso. Devuelve false si no habia
 * nada. Despues del fin, los setters ya no aceptan nada de esta medicion. */
bool interfaz_med_tomar(interfaz_med_lectura_t *l);

/* ---- encabezado ---- */
/* Ultima temperatura aceptada y el HAL_GetTick de cuando llego. Devuelve
 * false si nunca llego una. */
bool interfaz_temp_tomar(float *celsius, uint32_t *t_ms);
/* Ultimo estado de la bateria. false si nunca llego. */
bool interfaz_bat_tomar(uint8_t *nivel, bool *cargando);

/* ---- generador ---- */
const interfaz_gen_ops_t *interfaz_gen_ops(void);
/* Lo que quedo despues de una operacion (lo leen los getters). cfg = NULL
 * deja la configuracion como estaba. */
void interfaz_gen_vigente(const interfaz_gen_config_t *cfg, bool encendido);

/* ---- ajustes ---- */
/* Llama a la funcion registrada del ajuste con v. Si aplico, v queda
 * vigente (interfaz_ajuste_valor); si no (o no hay funcion, o v no es
 * valido), queda el anterior y se registra por USART2. Devuelve si
 * aplico. Solo desde el bucle principal. */
bool interfaz_aj_aplicar(interfaz_ajuste_t id, int32_t v);
/* Toma un valor pendiente de interfaz_ajuste_poner (el del menor id) y lo
 * saca del buzon. Devuelve false si no hay. */
bool interfaz_aj_tomar(interfaz_ajuste_t *id, int32_t *v);

#endif /* _INTERFAZ_INTERNO_H_ */
