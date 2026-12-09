/*
 * ui_bateria.h
 *
 * Nivel de bateria que MUESTRA la interfaz (modulo puro, sin HAL).
 *
 * Con el amplificador encendido la tension de la bateria cae y las barras
 * titilarian: el nivel mostrado cambia solo si el nivel nuevo se mantiene
 * UI_BATERIA_FILTRO_MS. Al arrancar, la primera lectura se muestra
 * enseguida.
 *
 * Mientras carga (CH_BT = 1, adaptador conectado) se muestra solo el
 * rayo, y el filtro no toma las lecturas (el indicador queda sin
 * alimentacion y las lineas leen 0). Al terminar la carga (CH_BT pasa de
 * 1 a 0, tambien si arranco cargando) el rayo sigue hasta que dos
 * lecturas seguidas del nivel coincidan (250 ms con el refresco de 4 Hz)
 * y se muestra ese nivel; si en UI_BATERIA_FIN_CARGA_MS no se repiten, se
 * muestra la ultima. El filtro queda para los cambios siguientes.
 */

#ifndef _UI_BATERIA_H_
#define _UI_BATERIA_H_

#include <stdbool.h>
#include <stdint.h>

typedef struct {
  bool     iniciado;      /* hubo una lectura sin carga                */
  bool     cargando;      /* se muestra el rayo                        */
  bool     fin_carga;     /* termino la carga: se espera que el nivel
                             se repita (el rayo sigue)                 */
  uint8_t  mostrado;      /* nivel que se muestra (0..4)               */
  uint8_t  candidato;     /* ultimo nivel leido                        */
  uint32_t t_candidato;   /* desde cuando se mantiene el candidato     */
  uint32_t t_fin;         /* primera lectura sin carga, al terminarla  */
} ui_bateria_t;

void ui_bateria_iniciar(ui_bateria_t *b);

/* Toma una lectura (nivel crudo y carga). Devuelve true si cambio lo que
 * hay que dibujar (nivel mostrado o carga). */
bool ui_bateria_actualizar(ui_bateria_t *b, uint8_t nivel, bool cargando, uint32_t ahora);

#endif /* _UI_BATERIA_H_ */
