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
  b->fin_carga   = false;
  b->mostrado    = 0u;
  b->candidato   = 0u;
  b->t_candidato = 0u;
  b->t_fin       = 0u;
}

/* muestra el nivel; el filtro sigue desde ese nivel */
static void mostrar(ui_bateria_t *b, uint8_t nivel, uint32_t ahora)
{
  b->iniciado    = true;
  b->mostrado    = nivel;
  b->candidato   = nivel;
  b->t_candidato = ahora;
}

bool ui_bateria_actualizar(ui_bateria_t *b, uint8_t nivel, bool cargando, uint32_t ahora)
{
  if (NULL == b)
    return false;

  if (cargando) {
    /* rayo; las lineas leen 0 (el indicador queda sin alimentacion): no
     * se toman. Si estaba terminando una carga, se espera de nuevo. */
    bool cambio = !b->cargando;
    b->cargando  = true;
    b->fin_carga = false;
    return cambio;
  }

  if (b->cargando) {
    /* termino la carga (CH_BT de 1 a 0): el rayo sigue hasta que dos
     * lecturas seguidas del nivel coincidan, y se muestra ese nivel; si
     * en UI_BATERIA_FIN_CARGA_MS no se repiten, la ultima */
    if (!b->fin_carga) {
      b->fin_carga = true;
      b->t_fin     = ahora;
      b->candidato = nivel;
      return false;
    }
    if ((nivel != b->candidato) && ((uint32_t)(ahora - b->t_fin) < UI_BATERIA_FIN_CARGA_MS)) {
      b->candidato = nivel;
      return false;
    }
    b->cargando  = false;
    b->fin_carga = false;
    mostrar(b, nivel, ahora);
    return true;
  }

  if (!b->iniciado) {
    /* primera lectura sin carga, al arrancar: se muestra enseguida */
    mostrar(b, nivel, ahora);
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
