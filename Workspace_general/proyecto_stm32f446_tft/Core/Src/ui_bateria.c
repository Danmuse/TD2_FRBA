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
    /* rayo; las lineas leen 0: no se toman. Al terminar, la ventana del
     * filtro empieza de nuevo. */
    bool cambio = !b->cargando;
    b->cargando    = true;
    b->candidato   = b->mostrado;
    b->t_candidato = ahora;
    return cambio;
  }

  if (!b->iniciado) {
    /* primera lectura sin carga: se muestra enseguida */
    b->iniciado    = true;
    b->cargando    = false;
    b->mostrado    = nivel;
    b->candidato   = nivel;
    b->t_candidato = ahora;
    return true;
  }

  bool cambio = false;
  if (b->cargando) {
    /* termino la carga: vuelven las barras (con el nivel de antes) */
    b->cargando = false;
    cambio = true;
  }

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
