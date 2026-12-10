/*
 * imagenes.h
 *
 * Tabla de las imagenes compiladas en esta version del cargador: solo las
 * que loader_config.h pone en 1 (y ninguna en VOLCAR o BORRAR_IMAGENES).
 */

#ifndef IMAGENES_H
#define IMAGENES_H

#include <stddef.h>

#include "cargador.h"

/* Devuelve la tabla y su cantidad (NULL y 0 si no hay imagenes) */
const img_desc_t *imagenes_tabla(size_t *cantidad);

#endif /* IMAGENES_H */
