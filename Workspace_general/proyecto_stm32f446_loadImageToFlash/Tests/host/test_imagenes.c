/*
 * test_imagenes.c
 *
 * Prueba de una tanda real: imagenes.c compilado con los headers de
 * Core/Inc/imagenes/ y la seleccion de loader_config.h (run.sh lo compila
 * una vez por tanda, con -D). Controla la tabla, que el CRC-32 de cada
 * array (calculado con fmap_crc32) sea el IMG_<X>_CRC32 que puso
 * img2flash.py (zlib), y graba, verifica y vuelca la tanda en la Flash
 * simulada.
 */

#include <stdio.h>
#include <string.h>

#include "cargador.h"
#include "flash_map.h"
#include "host.h"
#include "imagenes.h"
#include "loader_config.h"
#include "sim_w25q128.h"

static int s_fallas;

#define CHEQUEAR(c) chequear((c), #c, __LINE__)

static void chequear(bool ok, const char *txt, int linea)
{
  if (!ok) {
    printf("    FALLA linea %d: %s\n", linea, txt);
    s_fallas++;
  }
}

static int correr(cargador_modo_t modo, const img_desc_t *t, size_t n, uint32_t volcar_id)
{
  const cargador_cfg_t c = {
    .modo = modo, .imagenes = t, .n_imagenes = n, .volcar_id = volcar_id,
    .esperar_confirmacion = false, .borrar_confirmado = false
  };
  host_reiniciar();
  return cargador_ejecutar(&c);
}

int main(void)
{
  size_t n = 0u;
  const img_desc_t *t = imagenes_tabla(&n);
  uint32_t bytes = 0u;

  CHEQUEAR(t != NULL);
  CHEQUEAR(n == (size_t)LOADER_CANT_IMAGENES);
  for (size_t i = 0u; t != NULL && i < n; i++) {
    const img_desc_t *im = &t[i];
    const uint32_t crc = fmap_crc32(0u, im->datos, im->largo);
    printf("  %-14s id %2lu  %3lux%-3lu  %6lu B  CRC32 0x%08lX %s\n", im->nombre,
           (unsigned long)im->id, (unsigned long)im->ancho, (unsigned long)im->alto,
           (unsigned long)im->largo, (unsigned long)crc, (crc == im->crc32) ? "= header" : "DISTINTO");
    CHEQUEAR(crc == im->crc32);
    CHEQUEAR(im->formato == FMAP_FMT_RGB565_BE);
    CHEQUEAR(im->largo >= im->ancho * im->alto * 2u && im->largo <= FMAP_DATOS_MAX);
    if (im->id == FMAP_ID_HEADER) {
      CHEQUEAR(im->largo == FMAP_LARGO_HEADER && im->ancho == 240u && im->alto == 33u);
    } else if (im->id == FMAP_ID_MFRAME) {
      CHEQUEAR(im->largo == FMAP_LARGO_MFRAME && im->ancho == 240u && im->alto == 120u);
    } else {
      CHEQUEAR(im->largo == FMAP_LARGO_240X240 && im->ancho == 240u && im->alto == 240u);
    }
    bytes += im->largo;
  }
  CHEQUEAR(bytes == (uint32_t)LOADER_BYTES_IMAGENES);

  /* grabar, verificar y volcar la primera en la Flash simulada */
  sim_reiniciar();
  CHEQUEAR(correr(CARGADOR_GRABAR, t, n, 0u) == 0);
  for (size_t i = 0u; t != NULL && i < n; i++) {
    fmap_cab_t cab;
    const uint8_t *m = sim_memoria();
    CHEQUEAR(fmap_cab_validar(m + FMAP_CAB_DIR(t[i].id), t[i].id, &cab) == FMAP_CAB_VALIDA);
    CHEQUEAR(cab.crc32_datos == t[i].crc32 && cab.largo == t[i].largo);
    CHEQUEAR(memcmp(m + FMAP_DATOS_DIR(t[i].id), t[i].datos, t[i].largo) == 0);
  }
  CHEQUEAR(correr(CARGADOR_VERIFICAR, t, n, 0u) == 0);
  CHEQUEAR(strstr(host_salida(), "READY\r\n") != NULL);
  if (t != NULL) {
    CHEQUEAR(correr(CARGADOR_VOLCAR, NULL, 0u, t[0].id) == 0);
    CHEQUEAR(strstr(host_salida(), "READING\n") != NULL);
  }
  CHEQUEAR(sim_stats.errores == 0u);

  printf("%s tanda de %lu imagenes, %lu bytes\n", (s_fallas == 0) ? "OK   " : "FALLA",
         (unsigned long)n, (unsigned long)bytes);
  return (s_fallas == 0) ? 0 : 1;
}
