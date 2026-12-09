/*
 * ui_bateria.c
 *
 * Filtro del nivel de bateria mostrado (ver ui_bateria.h).
 */

#include "ui_bateria.h"

#include <stddef.h>

#include "ui_config.h"

void ui_bateria_iniciar(ui_bateria_t *b)
{
  if (NULL == b)
    return;
  b->iniciado    = false;
  b->cargando    = false;
  b->mostrado    = 0u;
  b->candidato   = 0u;
  b->t_candidato = 0u;
}

bool ui_bateria_actualizar(ui_bateria_t *b, uint8_t nivel, bool cargando, uint32_t ahora)
{
  if (NULL == b)
    return false;

  if (cargando) {
    /* rayo; las lineas leen 0 (el indicador queda sin alimentacion): no
     * se toman */
    bool cambio = !b->cargando;
    b->cargando = true;
    return cambio;
  }

  if (!b->iniciado || b->cargando) {
    /* primera lectura sin carga, al arrancar o al terminar la carga: se
     * muestra enseguida; el filtro queda para los cambios siguientes */
    b->iniciado    = true;
    b->cargando    = false;
    b->mostrado    = nivel;
    b->candidato   = nivel;
    b->t_candidato = ahora;
    return true;
  }

  bool cambio = false;
  if (nivel != b->candidato) {
    b->candidato   = nivel;
    b->t_candidato = ahora;
  } else if ((b->candidato != b->mostrado) &&
             ((uint32_t)(ahora - b->t_candidato) >= UI_BATERIA_FILTRO_MS)) {
    b->mostrado = b->candidato;
    cambio = true;
  }
  return cambio;
}
