/*
 * imagenes.c
 *
 * Tabla de las imagenes de esta compilacion (ver imagenes.h). Es el unico
 * archivo que incluye los headers de Core/Inc/imagenes/: cada uno define su
 * array de datos, y solo se incluyen los que loader_config.h pone en 1.
 */

#include "imagenes.h"

#include "flash_map.h"
#include "loader_config.h"

/* Los modos de loader_config.h (preprocesador) y los de cargador.h (enum)
 * tienen que ser los mismos numeros */
_Static_assert(LOADER_GRABAR == CARGADOR_GRABAR, "LOADER_GRABAR distinto de CARGADOR_GRABAR");
_Static_assert(LOADER_VERIFICAR == CARGADOR_VERIFICAR, "LOADER_VERIFICAR distinto de CARGADOR_VERIFICAR");
_Static_assert(LOADER_VOLCAR == CARGADOR_VOLCAR, "LOADER_VOLCAR distinto de CARGADOR_VOLCAR");
_Static_assert(LOADER_BORRAR_IMAGENES == CARGADOR_BORRAR_IMAGENES,
               "LOADER_BORRAR_IMAGENES distinto de CARGADOR_BORRAR_IMAGENES");

#define HAY_IMAGENES  (LOADER_USA_IMAGENES && (LOADER_CANT_IMAGENES > 0))

/* Una entrada de la tabla a partir de los #define IMG_<X>_... del header */
#define IMAGEN(id, nombre, X, datos) \
  { (id), (nombre), X##_ANCHO, X##_ALTO, X##_FORMATO, (datos), X##_BYTES, X##_CRC32 }

/* Las medidas del header generado tienen que ser las de flash_map.h */
#define CONTROLAR_240X240(X) \
  _Static_assert(X##_ANCHO == 240u && X##_ALTO == 240u && X##_BYTES == FMAP_LARGO_240X240 && \
                 X##_FORMATO == FMAP_FMT_RGB565_BE, #X ": no es 240x240 RGB565_BE (regenerarla)")

#if LOADER_USA_IMAGENES && LOADER_IMG_INSTR
#include "imagenes/img_instr.h"
CONTROLAR_240X240(IMG_INSTR);
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_INDUC
#include "imagenes/img_induc.h"
CONTROLAR_240X240(IMG_INDUC);
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_QMETER
#include "imagenes/img_qmeter.h"
CONTROLAR_240X240(IMG_QMETER);
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_SIG
#include "imagenes/img_sig.h"
CONTROLAR_240X240(IMG_SIG);
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_MBACK
#include "imagenes/img_mback.h"
CONTROLAR_240X240(IMG_MBACK);
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_MFRAME_ENTIRE
#include "imagenes/img_mframe_entire.h"
CONTROLAR_240X240(IMG_MFRAME_ENTIRE);
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_HEADER
#include "imagenes/img_header.h"
_Static_assert(IMG_HEADER_ANCHO == FMAP_HEADER_ANCHO && IMG_HEADER_ALTO == FMAP_HEADER_ALTO &&
               IMG_HEADER_BYTES == FMAP_LARGO_HEADER && IMG_HEADER_FORMATO == FMAP_FMT_RGB565_BE,
               "IMG_HEADER: no coincide con FMAP_HEADER_* de flash_map.h (regenerarla)");
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_MFRAME
#include "imagenes/img_mframe.h"
_Static_assert(IMG_MFRAME_ANCHO == 240u && IMG_MFRAME_ALTO == 120u &&
               IMG_MFRAME_BYTES == FMAP_LARGO_MFRAME && IMG_MFRAME_FORMATO == FMAP_FMT_RGB565_BE,
               "IMG_MFRAME: no es 240x120 RGB565_BE (regenerarla)");
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_SPLASH
#include "imagenes/img_splash.h"
CONTROLAR_240X240(IMG_SPLASH);
#endif
#if LOADER_USA_IMAGENES && LOADER_IMG_USERSET
#include "imagenes/img_userset.h"
CONTROLAR_240X240(IMG_USERSET);
#endif

#if HAY_IMAGENES
static const img_desc_t s_tabla[] = {
#if LOADER_IMG_INSTR
  IMAGEN(FMAP_ID_INSTR, "INSTR", IMG_INSTR, img_instr_datos),
#endif
#if LOADER_IMG_INDUC
  IMAGEN(FMAP_ID_INDUC, "INDUC", IMG_INDUC, img_induc_datos),
#endif
#if LOADER_IMG_QMETER
  IMAGEN(FMAP_ID_QMETER, "QMETER", IMG_QMETER, img_qmeter_datos),
#endif
#if LOADER_IMG_SIG
  IMAGEN(FMAP_ID_SIG, "SIG", IMG_SIG, img_sig_datos),
#endif
#if LOADER_IMG_MBACK
  IMAGEN(FMAP_ID_MBACK, "MBACK", IMG_MBACK, img_mback_datos),
#endif
#if LOADER_IMG_MFRAME_ENTIRE
  IMAGEN(FMAP_ID_MFRAME_ENTIRE, "MFRAME_ENTIRE", IMG_MFRAME_ENTIRE, img_mframe_entire_datos),
#endif
#if LOADER_IMG_HEADER
  IMAGEN(FMAP_ID_HEADER, "HEADER", IMG_HEADER, img_header_datos),
#endif
#if LOADER_IMG_MFRAME
  IMAGEN(FMAP_ID_MFRAME, "MFRAME", IMG_MFRAME, img_mframe_datos),
#endif
#if LOADER_IMG_SPLASH
  IMAGEN(FMAP_ID_SPLASH, "SPLASH", IMG_SPLASH, img_splash_datos),
#endif
#if LOADER_IMG_USERSET
  IMAGEN(FMAP_ID_USERSET, "USERSET", IMG_USERSET, img_userset_datos),
#endif
};
#endif

const img_desc_t *imagenes_tabla(size_t *cantidad)
{
#if HAY_IMAGENES
  *cantidad = sizeof s_tabla / sizeof s_tabla[0];
  return s_tabla;
#else
  *cantidad = 0u;
  return NULL;
#endif
}
