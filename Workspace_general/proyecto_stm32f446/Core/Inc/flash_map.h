/*
 * flash_map.h
 *
 * Mapa de la memoria Flash externa W25Q128JV (16 MB, QUADSPI) del
 * InducQGen v3.0. Es el contrato entre el cargador (LoadImageToFlash), el
 * programa principal (proyecto_stm32f446) y un futuro visor: los tres
 * incluyen este archivo. Solo usa <stdint.h>, <stdbool.h> y <stddef.h>:
 * no depende de la HAL ni de la libreria w25qxx.
 *
 * ZONAS
 *   0x000000 - 0x7FFFFF  imagenes: 32 slots de 256 KB, dir = id * 0x40000,
 *                        alineados a bloques de 64 KB.
 *   0x800000 - 0xFFFFFF  reservada para datos del programa principal
 *                        (configuracion, calibraciones). El cargador nunca
 *                        la borra ni la escribe.
 *
 * SLOT (256 KB)
 *   +0x0000  cabecera de 36 bytes, sola en su sector de 4 KB (W25Q_WriteClean
 *            borra sectores enteros: asi grabar los datos no la toca).
 *   +0x1000  datos, hasta FMAP_DATOS_MAX = 258048 bytes (una pantalla
 *            completa de 240x320 en RGB565 son 153600).
 *
 * CABECERA: 9 palabras de 32 bits en big-endian (byte alto primero, el mismo
 * criterio de la libreria: se pueden leer con W25Q_UINT32 o como bytes).
 *   off  campo         valor
 *    0   magic         0x49514749 ("IQGI")
 *    4   version       1
 *    8   id            numero de slot (FMAP_ID_...)
 *   12   ancho         pixeles
 *   16   alto          pixeles
 *   20   formato       FMAP_FMT_RGB565_BE (el 2, FMAP_FMT_PAL8, esta reservado)
 *   24   largo         bytes de datos desde +0x1000
 *   28   crc32_datos   CRC-32 de los 'largo' bytes de datos, tal como estan
 *                      en la Flash
 *   32   crc32_cab     CRC-32 de los bytes 0..31 de la cabecera: detecta una
 *                      cabecera grabada a medias (corte de energia)
 * El slot es valido solo si la cabecera pasa fmap_cab_validar(). Una cabecera
 * borrada (todo 0xFF) es un slot vacio.
 *
 * CRC-32: el estandar (polinomio 0xEDB88320 reflejado, valor inicial y final
 * invertidos), el mismo que zlib.crc32() de Python. Se calcula con
 * fmap_crc32(), que se puede encadenar por bloques como zlib.crc32(datos, crc).
 *
 * ORDEN DE GRABACION (a prueba de cortes, lo hace el cargador)
 *   1. borrar el sector de la cabecera: el slot queda invalido;
 *   2. grabar los datos;
 *   3. releerlos y verificarlos;
 *   4. recien ahi grabar la cabecera.
 * Si se corta en el medio, el slot queda invalido, nunca con datos a medias.
 *
 * FORMATO FMAP_FMT_RGB565_BE
 *   2 bytes por pixel, el byte alto primero (el orden en que el ILI9341
 *   recibe por SPI), fila por fila, de izquierda a derecha. Son los mismos
 *   bytes que espera tft_draw_buffer(): no hay que intercambiar nada.
 *   largo >= ancho * alto * 2; si sobra, son subimagenes documentadas aca
 *   (por ejemplo los iconos de bateria de HEADER).
 *
 * COMO LEE UNA IMAGEN EL PROGRAMA PRINCIPAL (por bloques, sin buffers del
 * tamano de la imagen):
 *
 *     uint8_t cab[FMAP_CAB_BYTES];
 *     fmap_cab_t c;
 *     uint32_t slot = FMAP_SLOT_DIR(FMAP_ID_INSTR);
 *     W25Q_Read(&g_flash, cab, W25Q_UINT8, sizeof cab,
 *               FMAP_POS(slot), FMAP_PAG(slot), true);
 *     if (fmap_cab_validar(cab, FMAP_ID_INSTR, &c) != FMAP_CAB_VALIDA) {
 *       ... la imagen no esta: dibujar otra cosa, no colgarse ...
 *     }
 *     static uint16_t buf[240 * 10];          // 10 filas, alineado a 2
 *     uint32_t dir = FMAP_DATOS_DIR(FMAP_ID_INSTR);
 *     for (uint32_t y = 0; y < c.alto; y += 10) {
 *       uint32_t filas = (c.alto - y < 10) ? c.alto - y : 10;
 *       uint32_t n = filas * c.ancho * 2;
 *       W25Q_Read(&g_flash, buf, W25Q_UINT8, n, FMAP_POS(dir), FMAP_PAG(dir), true);
 *       tft_draw_buffer(lcd, x0, (int16_t)(y0 + y), (uint16_t)c.ancho, (uint16_t)filas, buf);
 *       dir += n;
 *     }
 *
 *   - W25Q_UINT8: los bytes llegan tal cual estan en la Flash, que ya es el
 *     orden del SPI. Con W25Q_UINT16 la libreria los daria vuelta.
 *   - El ultimo parametro true usa la lectura rapida dual (0x3B), la misma
 *     con la que el cargador verifica.
 *   - FMAP_POS/FMAP_PAG pasan una direccion absoluta a los parametros
 *     position/startPage de la libreria.
 */

#ifndef FLASH_MAP_H
#define FLASH_MAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ------------------------------------------------------------------ */
/* Geometria y zonas                                                   */
/* ------------------------------------------------------------------ */
#define FMAP_TAM_TOTAL        0x1000000u   /* 16 MB                        */
#define FMAP_TAM_SECTOR       0x1000u      /* 4 KB: minimo que se borra     */
#define FMAP_TAM_BLOQUE       0x10000u     /* 64 KB                         */
#define FMAP_TAM_PAGINA       0x100u       /* 256 B: maximo que se programa */

#define FMAP_ZONA_IMG_INICIO  0x000000u
#define FMAP_ZONA_IMG_FIN     0x800000u    /* primera direccion fuera       */
#define FMAP_ZONA_RESERVADA   0x800000u    /* hasta el final: del principal */

#define FMAP_SLOT_TAM         0x40000u     /* 256 KB                        */
#define FMAP_SLOT_CANT        32u
#define FMAP_CAB_OFFSET       0x0000u
#define FMAP_DATOS_OFFSET     0x1000u
#define FMAP_DATOS_MAX        (FMAP_SLOT_TAM - FMAP_DATOS_OFFSET)   /* 258048 */

#define FMAP_SLOT_DIR(id)     ((uint32_t)(id) * FMAP_SLOT_TAM)
#define FMAP_CAB_DIR(id)      (FMAP_SLOT_DIR(id) + FMAP_CAB_OFFSET)
#define FMAP_DATOS_DIR(id)    (FMAP_SLOT_DIR(id) + FMAP_DATOS_OFFSET)

/* Direccion absoluta -> parametros position y startPage de la libreria.
 * En el programa principal startPage es uint32_t (libreria w25qxx de
 * 3d55357); la copia del cargador usa la libreria anterior (uint16_t) y
 * corta FMAP_PAG a 16 bits: alcanza, la W25Q128 tiene 65536 paginas. */
#define FMAP_POS(dir)         ((uint8_t)((uint32_t)(dir) & 0xFFu))
#define FMAP_PAG(dir)         ((uint32_t)(dir) >> 8)

/* ------------------------------------------------------------------ */
/* Imagenes (0 a 7: ids del sketch viejo, NUM_IMAGE; 8 y 9: nuevas)    */
/* ------------------------------------------------------------------ */
#define FMAP_ID_INSTR          0u   /* 240x240, ilustracion del instrumento   */
#define FMAP_ID_INDUC          1u   /* 240x240, ilustracion del inductometro  */
#define FMAP_ID_QMETER         2u   /* 240x240, ilustracion del Q-metro       */
#define FMAP_ID_SIG            3u   /* 240x240, ilustracion del generador     */
#define FMAP_ID_MBACK          4u   /* 240x240, fondo del menu                */
#define FMAP_ID_MFRAME_ENTIRE  5u   /* 240x240, marco del menu entero         */
#define FMAP_ID_HEADER         6u   /* 240x33 + 5 iconos de bateria           */
#define FMAP_ID_MFRAME         7u   /* 240x120, marco del menu                */
#define FMAP_ID_SPLASH         8u   /* 240x240, splash InducQGen              */
#define FMAP_ID_USERSET        9u   /* 240x240, ilustracion de USER SETTINGS  */
/* 10 a 31: libres */

/* Tamanos (sin casts: se usan en #if) */
#define FMAP_LARGO_240X240     115200u   /* 240 * 240 * 2 */
#define FMAP_LARGO_MFRAME      57600u    /* 240 * 120 * 2 */

/* HEADER: barra de 240x33 y despues los 5 iconos de 28x15, contiguos */
#define FMAP_HEADER_ANCHO      240u
#define FMAP_HEADER_ALTO       33u
#define FMAP_HEADER_BARRA_BYTES 15840u   /* 240 * 33 * 2, offset 0 */
#define FMAP_BAT_ANCHO         28u
#define FMAP_BAT_ALTO          15u
#define FMAP_BAT_BYTES         840u      /* 28 * 15 * 2 */
#define FMAP_BAT_CANT          5u
#define FMAP_BAT_CARGANDO      0u        /* el rayo                       */
#define FMAP_BAT_4_RAYAS       1u
#define FMAP_BAT_3_RAYAS       2u
#define FMAP_BAT_2_RAYAS       3u
#define FMAP_BAT_1_RAYA        4u
/* Offset del icono n dentro de los datos de HEADER */
#define FMAP_BAT_OFFSET(n)     (FMAP_HEADER_BARRA_BYTES + (uint32_t)(n) * FMAP_BAT_BYTES)
#define FMAP_LARGO_HEADER      20040u    /* 15840 + 5 * 840 */

/* ------------------------------------------------------------------ */
/* Formatos de datos                                                   */
/* ------------------------------------------------------------------ */
#define FMAP_FMT_RGB565_BE     1u   /* 2 bytes por pixel, byte alto primero */
#define FMAP_FMT_PAL8          2u   /* RESERVADO: paleta de 8 bits, sin definir */

#define FMAP_ANCHO_MAX         320u
#define FMAP_ALTO_MAX          320u

/* ------------------------------------------------------------------ */
/* Cabecera                                                            */
/* ------------------------------------------------------------------ */
#define FMAP_CAB_MAGIC         0x49514749u   /* "IQGI" */
#define FMAP_CAB_VERSION       1u
#define FMAP_CAB_BYTES         36u

typedef struct {
  uint32_t magic;
  uint32_t version;
  uint32_t id;
  uint32_t ancho;
  uint32_t alto;
  uint32_t formato;
  uint32_t largo;
  uint32_t crc32_datos;
  uint32_t crc32_cab;
} fmap_cab_t;

typedef enum {
  FMAP_CAB_VALIDA = 0,
  FMAP_CAB_VACIA,          /* todo 0xFF: slot sin grabar o borrado          */
  FMAP_CAB_MAGIC_MAL,      /* no es una cabecera de este mapa              */
  FMAP_CAB_CRC_MAL,        /* cabecera a medio grabar o danada             */
  FMAP_CAB_VERSION_MAL,
  FMAP_CAB_ID_MAL,         /* el id no coincide con el slot                */
  FMAP_CAB_FORMATO_MAL,    /* formato desconocido o reservado              */
  FMAP_CAB_MEDIDAS_MAL     /* ancho, alto o largo fuera de rango           */
} fmap_cab_estado_t;

/* CRC-32 estandar (zlib.crc32). Empezar con crc = 0 y encadenar:
 * fmap_crc32(fmap_crc32(0, a, na), b, nb) == CRC de a seguido de b. */
static inline uint32_t fmap_crc32(uint32_t crc, const void *datos, size_t n)
{
  static const uint32_t tabla[16] = {
    0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu,
    0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
    0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu,
    0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu
  };
  const uint8_t *p = (const uint8_t *)datos;
  crc = ~crc;
  while (n-- > 0u) {
    crc ^= *p++;
    crc = (crc >> 4) ^ tabla[crc & 0x0Fu];
    crc = (crc >> 4) ^ tabla[crc & 0x0Fu];
  }
  return ~crc;
}

static inline void fmap_be32_poner(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}

static inline uint32_t fmap_be32_tomar(const uint8_t *p)
{
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

/* Arma los 36 bytes de la cabecera, como quedan en la Flash */
static inline void fmap_cab_armar(uint8_t out[FMAP_CAB_BYTES], uint32_t id,
                                  uint32_t ancho, uint32_t alto, uint32_t formato,
                                  uint32_t largo, uint32_t crc32_datos)
{
  fmap_be32_poner(&out[0], FMAP_CAB_MAGIC);
  fmap_be32_poner(&out[4], FMAP_CAB_VERSION);
  fmap_be32_poner(&out[8], id);
  fmap_be32_poner(&out[12], ancho);
  fmap_be32_poner(&out[16], alto);
  fmap_be32_poner(&out[20], formato);
  fmap_be32_poner(&out[24], largo);
  fmap_be32_poner(&out[28], crc32_datos);
  fmap_be32_poner(&out[32], fmap_crc32(0u, out, 32u));
}

/* Valida los 36 bytes leidos del slot 'id'. Si cab no es NULL, deja los
 * campos (aunque la cabecera no sea valida, para informar). */
static inline fmap_cab_estado_t fmap_cab_validar(const uint8_t raw[FMAP_CAB_BYTES],
                                                 uint32_t id, fmap_cab_t *cab)
{
  fmap_cab_t c;
  bool vacia = true;
  for (uint32_t i = 0u; i < FMAP_CAB_BYTES; i++) {
    if (raw[i] != 0xFFu) {
      vacia = false;
      break;
    }
  }
  c.magic       = fmap_be32_tomar(&raw[0]);
  c.version     = fmap_be32_tomar(&raw[4]);
  c.id          = fmap_be32_tomar(&raw[8]);
  c.ancho       = fmap_be32_tomar(&raw[12]);
  c.alto        = fmap_be32_tomar(&raw[16]);
  c.formato     = fmap_be32_tomar(&raw[20]);
  c.largo       = fmap_be32_tomar(&raw[24]);
  c.crc32_datos = fmap_be32_tomar(&raw[28]);
  c.crc32_cab   = fmap_be32_tomar(&raw[32]);
  if (cab != NULL) {
    *cab = c;
  }
  if (vacia) {
    return FMAP_CAB_VACIA;
  }
  if (c.magic != FMAP_CAB_MAGIC) {
    return FMAP_CAB_MAGIC_MAL;
  }
  if (c.crc32_cab != fmap_crc32(0u, raw, 32u)) {
    return FMAP_CAB_CRC_MAL;
  }
  if (c.version != FMAP_CAB_VERSION) {
    return FMAP_CAB_VERSION_MAL;
  }
  if (c.id != id || id >= FMAP_SLOT_CANT) {
    return FMAP_CAB_ID_MAL;
  }
  if (c.formato != FMAP_FMT_RGB565_BE) {
    return FMAP_CAB_FORMATO_MAL;
  }
  if (c.ancho == 0u || c.ancho > FMAP_ANCHO_MAX || c.alto == 0u || c.alto > FMAP_ALTO_MAX ||
      c.largo < c.ancho * c.alto * 2u || c.largo > FMAP_DATOS_MAX) {
    return FMAP_CAB_MEDIDAS_MAL;
  }
  return FMAP_CAB_VALIDA;
}

static inline const char *fmap_cab_estado_texto(fmap_cab_estado_t e)
{
  switch (e) {
    case FMAP_CAB_VALIDA:      return "valida";
    case FMAP_CAB_VACIA:       return "vacia (todo 0xFF)";
    case FMAP_CAB_MAGIC_MAL:   return "magic distinto (no es una cabecera de este mapa)";
    case FMAP_CAB_CRC_MAL:     return "CRC de la cabecera mal (grabacion cortada o danada)";
    case FMAP_CAB_VERSION_MAL: return "version desconocida";
    case FMAP_CAB_ID_MAL:      return "el id no coincide con el slot";
    case FMAP_CAB_FORMATO_MAL: return "formato desconocido o reservado";
    case FMAP_CAB_MEDIDAS_MAL: return "ancho, alto o largo fuera de rango";
    default:                   return "?";
  }
}

#endif /* FLASH_MAP_H */
