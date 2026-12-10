/*
 * cargador.h
 *
 * Logica del cargador de imagenes de la W25Q128: graba, verifica, vuelca o
 * borra la zona de imagenes segun cargador_cfg_t (la arma main.c con
 * loader_config.h). No depende de la placa: compila tambien en la PC contra
 * un simulador de la Flash (Tests/host).
 *
 * Al terminar imprime "READY" o "CRASH!! <codigo> <nombre>" y devuelve el
 * codigo (0 = READY).
 */

#ifndef CARGADOR_H
#define CARGADOR_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Valores iguales a los LOADER_... de loader_config.h */
typedef enum {
  CARGADOR_GRABAR = 1,
  CARGADOR_VERIFICAR = 2,
  CARGADOR_VOLCAR = 3,
  CARGADOR_BORRAR_IMAGENES = 4
} cargador_modo_t;

/* Una imagen compilada en el cargador */
typedef struct {
  uint32_t id;              /* slot: FMAP_ID_...                         */
  const char *nombre;
  uint32_t ancho;
  uint32_t alto;
  uint32_t formato;         /* FMAP_FMT_RGB565_BE                        */
  const uint8_t *datos;     /* los bytes exactos que van a la Flash      */
  uint32_t largo;           /* bytes                                     */
  uint32_t crc32;           /* el que calculo img2flash.py (zlib.crc32)  */
} img_desc_t;

typedef struct {
  cargador_modo_t modo;
  const img_desc_t *imagenes;   /* puede ser NULL si n_imagenes es 0      */
  size_t n_imagenes;
  uint32_t volcar_id;           /* slot de CARGADOR_VOLCAR                */
  bool esperar_confirmacion;    /* ENTER o 's' antes de escribir o borrar */
  bool borrar_confirmado;       /* segunda confirmacion de BORRAR         */
} cargador_cfg_t;

/* Codigos de resultado. Del 0 al 7 son los de la libreria (W25Qxx_result_t):
 * 0 OK, 1 UPDATE_ERR, 2 PAGE_BLOCK_INVALID, 3 OVERFLOW_INVALID,
 * 4 INCORRECT_MODIFIER, 5 LATCHED_INVALID, 6 INCOMPATIBLE_MODULE, 7 TIMEOUT */
#define CARGADOR_OK                 0
#define CARGADOR_ERR_MODELO         20  /* la Flash no es una W25Q128JV            */
#define CARGADOR_ERR_VERIFICACION   21  /* lo grabado no coincide (0x3B y 0x03)    */
#define CARGADOR_ERR_LECTURA_DUAL   22  /* 0x3B falla y 0x03 lee bien: la senal    */
#define CARGADOR_ERR_CRC_ORIGEN     23  /* un array compilado no da su CRC         */
#define CARGADOR_ERR_CABECERA       24  /* la cabecera releida no coincide         */
#define CARGADOR_ERR_DIFERENCIAS    25  /* VERIFICAR encontro diferencias          */
#define CARGADOR_ERR_CANCELADO      26  /* se respondio 'n' o ESC: no se escribio  */
#define CARGADOR_ERR_CONFIG         27  /* configuracion o tabla de imagenes mal   */
#define CARGADOR_ERR_ERROR_HANDLER  99  /* se llego a Error_Handler (main.c)       */

int cargador_ejecutar(const cargador_cfg_t *cfg);

const char *cargador_nombre_error(int codigo);

#endif /* CARGADOR_H */
