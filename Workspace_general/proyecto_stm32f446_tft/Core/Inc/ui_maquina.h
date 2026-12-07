/*
 * ui_maquina.h
 *
 * La interfaz como objeto activo del framework de la materia: los estados
 * son las pantallas; los eventos (pulsador y TimeEvent) llegan a su cola
 * y se despachan desde el bucle principal.
 *
 *   SPLASH --TIMEOUT 1 s--> MENU <-------------------------------------+
 *                          corta: opcion siguiente (ciclica)           |
 *                          larga / muy larga: entrar                   |
 *                            v                                         |
 *                       ILUSTRACION --TIMEOUT 1 s--> INDUCTANCIA,      |
 *                                                    GENERADOR o       |
 *                                                    CALIDAD           |
 *   INDUCTANCIA / CALIDAD: corta = medir de nuevo; larga / muy larga --+
 *   GENERADOR (estado extendido: foco franja..FREQUENCY, edicion):
 *     sin edicion, corta: foco siguiente (franja -> AMPLITUDE -> OFFSET
 *       -> SIG. TYPE -> MULTIPLIER -> FREQUENCY -> franja)
 *     foco en la franja: larga = encender/apagar; muy larga = volver al
 *       menu si esta apagado, si no "TURN OFF FIRST" (1,5 s)
 *     foco en un campo: larga = editar (el valor parpadea 850/230 ms);
 *       editando: corta = un paso (se aplica en vivo), larga = confirmar
 *     donde la muy larga no tiene accion propia, es una larga
 *
 * Reglas: una pulsacion solo cuenta en la pantalla donde empezo; cada
 * pantalla se dibuja completa en ENTRY y despues solo cambian los campos.
 * Refresco de datos (bateria, progreso, indicador de la ayuda) a 4 Hz.
 */

#ifndef _UI_MAQUINA_H_
#define _UI_MAQUINA_H_

#include <stdbool.h>
#include <stdint.h>

#include "ili9341.h"
#include "tft_pant_generador.h"

/* Arranca el objeto activo y dibuja el splash. lcd puede ser NULL (la
 * logica funciona igual, sin dibujar). Despues de tft init. */
void ui_maquina_iniciar(ili9341_t *lcd);

/* En cada vuelta del bucle principal (nunca desde una ISR): un
 * TimeEvent_run_iteration por cada ms transcurrido segun HAL_GetTick()
 * (recupera los ms si el bucle se demoro), muestreo del pulsador y
 * despacho de los eventos. */
void ui_maquina_tick(void);

/* --- Consulta (diagnostico y tests) --- */
typedef enum {
  UI_PANT_SPLASH = 0,
  UI_PANT_MENU,
  UI_PANT_ILUSTRACION,
  UI_PANT_INDUCTANCIA,
  UI_PANT_CALIDAD,
  UI_PANT_GENERADOR
} ui_pantalla_t;

typedef struct {
  ui_pantalla_t   pantalla;
  uint8_t         seleccion;     /* opcion del menu                     */
  uint8_t         seccion;       /* seccion elegida (tft_seccion_t)     */
  tft_gen_vista_t gen;           /* vista del generador                 */
  uint8_t         bat_nivel;     /* nivel de bateria mostrado           */
  bool            bat_cargando;
  const char     *ayuda;         /* texto actual de la linea de ayuda   */
  uint32_t        perdidos;      /* eventos descartados por cola llena  */
} ui_maquina_info_t;

void ui_maquina_info(ui_maquina_info_t *info);

#endif /* _UI_MAQUINA_H_ */
