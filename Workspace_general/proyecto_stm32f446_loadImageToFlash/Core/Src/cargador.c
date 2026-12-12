/*
 * cargador.c
 *
 * Logica del cargador de imagenes de la W25Q128 (ver cargador.h y
 * flash_map.h). Usa la libreria w25qxx tal cual, flash_diag para el ID y los
 * registros, la consola (con_*) y la plataforma (plat_*). No toca la placa
 * directamente: compila tambien en la PC contra un simulador de la Flash.
 *
 * Reglas que respeta:
 *  - Escribe y borra solo dentro de la zona de imagenes (0x000000-0x7FFFFF).
 *  - Graba cada imagen en el orden de flash_map.h: borra la cabecera,
 *    escribe los datos, los verifica y recien ahi escribe la cabecera.
 *  - Los datos se escriben de a un sector de 4 KB alineado: W25Q_WriteClean
 *    borra los sectores que toca, y un tramo desalineado borraria la cola
 *    del anterior.
 *  - Verifica releyendo con la lectura rapida dual (0x3B), la del principal;
 *    si un bloque falla, lo relee con la estandar (0x03) para separar un
 *    problema de senal de un dato mal grabado.
 *  - Lee de a bloques con un unico buffer: nada del tamano de una imagen en
 *    RAM.
 */

#include "cargador.h"

#include <string.h>

#include "consola.h"
#include "flash_diag.h"
#include "flash_map.h"
#include "plataforma.h"
#include "w25qxx.h"

#ifndef W25QXX_USE_DUAL_OUTPUT_READ
#error "cargador.c: la verificacion usa la lectura dual 0x3B (la del principal): falta W25QXX_USE_DUAL_OUTPUT_READ en w25qxx.h"
#endif

#define BLOQUE              FMAP_TAM_SECTOR   /* lectura y verificacion: 4 KB     */
#define FRANJA_VOLCADO      4800u             /* 10 filas de 240 px (sketch viejo) */
#define VALORES_POR_LINEA   128u              /* 256 / 2, como el sketch viejo     */
#define LARGO_VOLCADO_VIEJO 115200u           /* lo que volcaba el sketch viejo    */
#define BLOQUES_ZONA_IMG    ((FMAP_ZONA_IMG_FIN - FMAP_ZONA_IMG_INICIO) / FMAP_TAM_BLOQUE)
#define ESPERA_TECLA_MS     50u

#define UL(x)  ((unsigned long)(x))

typedef enum { CMP_IGUAL, CMP_DISTINTO, CMP_ERROR } cmp_t;

/* Unico buffer de lectura (4800 B): sirve para los bloques de 4 KB y para las
 * franjas del volcado */
static uint8_t s_buf[FRANJA_VOLCADO];

/* Salida del volcado: se arma por pedazos para no llamar a printf por valor */
static char s_sal[256];
static size_t s_sal_n;

/* Durante el volcado leer() no escribe nada (romperia el formato): solo
 * cuenta los reintentos con 0x03, que se informan al final */
static bool s_silencio;
static uint32_t s_reintentos;

/* ------------------------------------------------------------------ */
/* Nombres                                                             */
/* ------------------------------------------------------------------ */

const char *cargador_nombre_error(int codigo)
{
  static const char *const lib[] = {
    "OK", "UPDATE_ERR", "PAGE_BLOCK_INVALID", "OVERFLOW_INVALID",
    "INCORRECT_MODIFIER", "LATCHED_INVALID", "INCOMPATIBLE_MODULE", "TIMEOUT"
  };
  if (codigo >= 0 && codigo < (int)(sizeof lib / sizeof lib[0])) {
    return lib[codigo];
  }
  switch (codigo) {
    case CARGADOR_ERR_MODELO:        return "MODELO";
    case CARGADOR_ERR_VERIFICACION:  return "VERIFICACION";
    case CARGADOR_ERR_LECTURA_DUAL:  return "LECTURA_DUAL";
    case CARGADOR_ERR_CRC_ORIGEN:    return "CRC_ORIGEN";
    case CARGADOR_ERR_CABECERA:      return "CABECERA";
    case CARGADOR_ERR_DIFERENCIAS:   return "DIFERENCIAS";
    case CARGADOR_ERR_CANCELADO:     return "CANCELADO";
    case CARGADOR_ERR_CONFIG:        return "CONFIG";
    case CARGADOR_ERR_ERROR_HANDLER: return "ERROR_HANDLER";
    default:                         return "DESCONOCIDO";
  }
}

static const char *nombre_modo(cargador_modo_t m)
{
  switch (m) {
    case CARGADOR_GRABAR:          return "GRABAR";
    case CARGADOR_VERIFICAR:       return "VERIFICAR";
    case CARGADOR_VOLCAR:          return "VOLCAR";
    case CARGADOR_BORRAR_IMAGENES: return "BORRAR_IMAGENES";
    default:                       return "?";
  }
}

static uint32_t minimo(uint32_t a, uint32_t b)
{
  return (a < b) ? a : b;
}

static uint32_t sectores_de(uint32_t largo)
{
  return (largo + FMAP_TAM_SECTOR - 1u) / FMAP_TAM_SECTOR;
}

/* ------------------------------------------------------------------ */
/* Errores de la libreria y recuperacion                               */
/* ------------------------------------------------------------------ */

static bool hubo_timeout(void)
{
  return (HAL_QSPI_GetError(g_flash.hqspi) & HAL_QSPI_ERROR_TIMEOUT) != 0u;
}

/*
 * Deja el QUADSPI y la Flash como recien arrancados. Hace falta despues de un
 * error: tras un timeout la HAL queda en estado ERROR y HAL_QSPI_Abort (lo
 * que llama la libreria) no hace nada en ese estado, asi que todas las
 * llamadas siguientes fallarian.
 */
static bool recuperar_flash(void)
{
  plat_qspi_reiniciar();
  const W25Qxx_result_t r = W25Q_Begin(&g_flash);
  if (r != W25QXX_OK) {
    if (!s_silencio) {
      con_printf("  No se pudo recuperar la comunicacion con la Flash (W25Q_Begin: %d %s)\r\n",
                 (int)r, cargador_nombre_error((int)r));
    }
    return false;
  }
  return true;
}

/* Informa un error de la libreria al escribir o borrar, recupera el QUADSPI
 * y muestra SR1 para el diagnostico. Devuelve el codigo de la libreria. */
static int falla_flash(W25Qxx_result_t r, const char *que, uint32_t dir)
{
  uint8_t sr1 = 0u;
  con_printf("  ERROR %s en 0x%06lX: la libreria devolvio %d %s\r\n", que, UL(dir), (int)r,
             cargador_nombre_error((int)r));
  if (hubo_timeout()) {
    con_printf("  El QUADSPI informo TIMEOUT: la Flash no termino a tiempo (BUSY no bajo)\r\n"
               "  o dejo de responder.\r\n");
  }
  if (recuperar_flash() && diag_leer_sr(g_flash.hqspi, DIAG_LEER_SR1, &sr1)) {
    con_printf("  Despues de reiniciar el QUADSPI y la Flash: SR1 = 0x%02X\r\n", (unsigned)sr1);
  }
  return (int)r;
}

/* Lee n bytes de dir con 0x3B; si la libreria falla, recupera y reintenta
 * una vez con 0x03. Para leer sin referencia (cabeceras, CRC, volcado). */
static W25Qxx_result_t leer(uint32_t dir, uint8_t *buf, uint32_t n)
{
  W25Qxx_result_t r = W25Q_Read(&g_flash, buf, W25Q_UINT8, n, FMAP_POS(dir), FMAP_PAG(dir), true);
  if (r == W25QXX_OK) {
    return r;
  }
  s_reintentos++;
  if (!s_silencio) {
    con_printf("  La lectura dual (0x3B) de 0x%06lX fallo: %d %s%s; se reintenta con 0x03\r\n",
               UL(dir), (int)r, cargador_nombre_error((int)r), hubo_timeout() ? " (TIMEOUT)" : "");
  }
  if (!recuperar_flash()) {
    return r;
  }
  r = W25Q_Read(&g_flash, buf, W25Q_UINT8, n, FMAP_POS(dir), FMAP_PAG(dir), false);
  if (r != W25QXX_OK) {
    if (!s_silencio) {
      con_printf("  La lectura estandar (0x03) tambien fallo: %d %s\r\n", (int)r,
                 cargador_nombre_error((int)r));
    }
    (void)recuperar_flash();
  }
  return r;
}

/* ------------------------------------------------------------------ */
/* Verificacion                                                        */
/* ------------------------------------------------------------------ */

static uint8_t esperado(const uint8_t *ref, uint32_t i)
{
  return (ref != NULL) ? ref[i] : 0xFFu;
}

/* Lee n bytes de dir y los compara con ref (NULL = todo 0xFF) */
static cmp_t comparar_bloque(uint32_t dir, const uint8_t *ref, uint32_t n, bool rapida,
                             uint32_t *dif, W25Qxx_result_t *res)
{
  *res = W25Q_Read(&g_flash, s_buf, W25Q_UINT8, n, FMAP_POS(dir), FMAP_PAG(dir), rapida);
  if (*res != W25QXX_OK) {
    return CMP_ERROR;
  }
  for (uint32_t i = 0u; i < n; i++) {
    if (s_buf[i] != esperado(ref, i)) {
      *dif = i;
      return CMP_DISTINTO;
    }
  }
  return CMP_IGUAL;
}

/*
 * Compara 'largo' bytes desde dir0 con ref (NULL = todo 0xFF), de a bloques
 * de 4 KB, con la lectura dual 0x3B. Si un bloque falla lo relee con 0x03:
 *   0x03 bien             -> CARGADOR_ERR_LECTURA_DUAL (los datos estan; falla la senal)
 *   0x03 tambien difiere  -> CARGADOR_ERR_VERIFICACION
 *   error de la libreria  -> su codigo
 * Si crc no es NULL deja el CRC-32 de lo leido.
 */
static int verificar_rango(const char *que, uint32_t dir0, const uint8_t *ref, uint32_t largo,
                           uint32_t *crc)
{
  uint32_t c = 0u;

  for (uint32_t off = 0u; off < largo; off += BLOQUE) {
    const uint32_t n = minimo(BLOQUE, largo - off);
    const uint32_t dir = dir0 + off;
    const uint8_t *r = (ref != NULL) ? &ref[off] : NULL;
    uint32_t i1 = 0u;
    uint32_t i2 = 0u;
    W25Qxx_result_t r1 = W25QXX_OK;
    W25Qxx_result_t r2 = W25QXX_OK;

    const cmp_t c1 = comparar_bloque(dir, r, n, true, &i1, &r1);
    if (c1 == CMP_IGUAL) {
      c = fmap_crc32(c, s_buf, n);
      continue;
    }

    if (c1 == CMP_ERROR) {
      con_printf("  %s: la lectura dual (0x3B) de 0x%06lX fallo: %d %s%s\r\n", que, UL(dir),
                 (int)r1, cargador_nombre_error((int)r1), hubo_timeout() ? " (TIMEOUT)" : "");
      if (!recuperar_flash()) {
        return (int)r1;
      }
    } else {
      con_printf("  %s: con 0x3B difiere el byte 0x%06lX: esperado 0x%02X, leido 0x%02X\r\n",
                 que, UL(dir + i1), (unsigned)esperado(r, i1), (unsigned)s_buf[i1]);
    }

    const cmp_t c2 = comparar_bloque(dir, r, n, false, &i2, &r2);
    if (c2 == CMP_IGUAL) {
      con_printf("  %s: con la lectura estandar (0x03) el bloque 0x%06lX esta bien.\r\n"
                 "  Los datos estan grabados: falla la lectura dual (IO0 + IO1 a 45 MHz).\r\n",
                 que, UL(dir));
      return CARGADOR_ERR_LECTURA_DUAL;
    }
    if (c2 == CMP_ERROR) {
      con_printf("  %s: la lectura estandar (0x03) tambien fallo: %d %s\r\n", que, (int)r2,
                 cargador_nombre_error((int)r2));
      (void)recuperar_flash();
      return (int)r2;
    }
    con_printf("  %s: con 0x03 tambien difiere: byte 0x%06lX esperado 0x%02X, leido 0x%02X\r\n",
               que, UL(dir + i2), (unsigned)esperado(r, i2), (unsigned)s_buf[i2]);
    return CARGADOR_ERR_VERIFICACION;
  }
  if (crc != NULL) {
    *crc = c;
  }
  return 0;
}

/* CRC-32 de los 'largo' bytes de datos del slot id */
static int crc_de_slot(uint32_t id, uint32_t largo, bool rapida, uint32_t *crc)
{
  uint32_t c = 0u;
  for (uint32_t off = 0u; off < largo; off += BLOQUE) {
    const uint32_t n = minimo(BLOQUE, largo - off);
    const uint32_t dir = FMAP_DATOS_DIR(id) + off;
    W25Qxx_result_t r;
    if (rapida) {
      r = leer(dir, s_buf, n);
    } else {
      r = W25Q_Read(&g_flash, s_buf, W25Q_UINT8, n, FMAP_POS(dir), FMAP_PAG(dir), false);
      if (r != W25QXX_OK) {
        (void)recuperar_flash();
      }
    }
    if (r != W25QXX_OK) {
      return (int)r;
    }
    c = fmap_crc32(c, s_buf, n);
  }
  *crc = c;
  return 0;
}

/* ------------------------------------------------------------------ */
/* Arranque                                                            */
/* ------------------------------------------------------------------ */

static void banner(const cargador_cfg_t *cfg)
{
  con_printf("\r\n==================================================\r\n");
  con_printf("LoadImageToFlash: cargador de imagenes de la W25Q128\r\n");
  con_printf("InducQGen v3.0 - TD2 UTN FRBA - Grupo 1\r\n");
  con_printf("Compilado: %s %s\r\n", __DATE__, __TIME__);
  con_printf("Modo: %s\r\n", nombre_modo(cfg->modo));
  con_printf("==================================================\r\n");
}

static int iniciar_flash(void)
{
  const char *modelo = "";
  uint32_t jedec = 0u;
  uint8_t sr1 = 0u;
  uint8_t sr2 = 0u;
  uint8_t sr3 = 0u;

  W25Qxx_result_t r = W25Q_Begin(&g_flash);
  bool timeout = hubo_timeout();
  bool id_ok = diag_leer_jedec(g_flash.hqspi, &jedec);
  if (!id_ok) {
    /* la HAL pudo quedar en estado ERROR: se reinicia y se prueba otra vez */
    timeout = timeout || hubo_timeout();
    plat_qspi_reiniciar();
    id_ok = diag_leer_jedec(g_flash.hqspi, &jedec);
    timeout = timeout || hubo_timeout();
    if (id_ok && r != W25QXX_OK) {
      /* W25Q_Begin pudo fallar por la HAL trabada y no por el ID: se repite
       * con el QUADSPI limpio para no culpar al chip */
      con_printf("Flash: el QUADSPI quedo trabado al arrancar%s; se reinicio y se repite W25Q_Begin\r\n",
                 timeout ? " (TIMEOUT)" : "");
      r = W25Q_Begin(&g_flash);
    }
  }
  if (!id_ok) {
    con_printf("Flash: no se pudo leer el ID JEDEC (0x9F): error del QUADSPI%s\r\n",
               timeout ? " (TIMEOUT)" : "");
    con_printf("  Revisar la alimentacion de la Flash y PB2 (CLK), PB6 (/CS), PC9 (IO0) y PC10 (IO1).\r\n");
    return (r != W25QXX_OK) ? (int)r : (int)W25QXX_UPDATE_ERR;
  }

  const diag_modelo_t m = diag_modelo(jedec, &modelo);
  con_printf("Flash: ID JEDEC 0x%06lX -> %s\r\n", UL(jedec), modelo);
  if (r != W25QXX_OK) {
    con_printf("  W25Q_Begin devolvio %d %s: la libreria no reconoce este ID.\r\n", (int)r,
               cargador_nombre_error((int)r));
    if (m == DIAG_MODELO_SIN_RESPUESTA) {
      con_printf("  La Flash no responde: revisar alimentacion, cableado y /HOLD (IO3) a 3,3 V.\r\n");
    }
    return (int)r;
  }
  if (m != DIAG_MODELO_W25Q128) {
    con_printf("  Se esperaba una W25Q128JV (0xEF4018 o 0xEF7018): el mapa de flash_map.h\r\n"
               "  usa 16 MB (la mitad alta es del programa principal).\r\n");
    return CARGADOR_ERR_MODELO;
  }
  if (!diag_leer_sr(g_flash.hqspi, DIAG_LEER_SR1, &sr1) ||
      !diag_leer_sr(g_flash.hqspi, DIAG_LEER_SR2, &sr2) ||
      !diag_leer_sr(g_flash.hqspi, DIAG_LEER_SR3, &sr3)) {
    con_printf("  No se pudieron leer los registros de estado (0x05/0x35/0x15).\r\n");
    (void)recuperar_flash();
    return (int)W25QXX_UPDATE_ERR;
  }
  con_printf("Registros de estado (solo diagnostico, no se modifican):\r\n");
  (void)diag_imprimir_sr(sr1, sr2, sr3);
  return 0;
}

/* Controla la tabla de imagenes y el CRC-32 de cada array compilado */
static int chequear_imagenes(const cargador_cfg_t *cfg)
{
  uint32_t usados = 0u;   /* un bit por slot: ids repetidos */

  if (cfg->n_imagenes > 0u && cfg->imagenes == NULL) {
    return CARGADOR_ERR_CONFIG;
  }
  if (cfg->modo == CARGADOR_GRABAR && cfg->n_imagenes == 0u) {
    con_printf("GRABAR sin imagenes: elegir alguna en loader_config.h\r\n");
    return CARGADOR_ERR_CONFIG;
  }
  for (size_t i = 0u; i < cfg->n_imagenes; i++) {
    const img_desc_t *im = &cfg->imagenes[i];
    const char *nombre = (im->nombre != NULL) ? im->nombre : "?";
    const bool medidas_ok = im->ancho > 0u && im->ancho <= FMAP_ANCHO_MAX &&
                            im->alto > 0u && im->alto <= FMAP_ALTO_MAX &&
                            im->largo >= im->ancho * im->alto * 2u && im->largo <= FMAP_DATOS_MAX;
    if (im->id >= FMAP_SLOT_CANT || (usados & ((uint32_t)1u << im->id)) != 0u ||
        im->datos == NULL || im->nombre == NULL || im->formato != FMAP_FMT_RGB565_BE || !medidas_ok) {
      con_printf("Imagen %s (id %lu): descripcion invalida (id repetido o fuera de rango,\r\n"
                 "  formato o medidas)\r\n", nombre, UL(im->id));
      return CARGADOR_ERR_CONFIG;
    }
    usados |= (uint32_t)1u << im->id;

    const uint32_t crc = fmap_crc32(0u, im->datos, im->largo);
    if (crc != im->crc32) {
      con_printf("Imagen %s: el array compilado da CRC32 0x%08lX y su header dice 0x%08lX.\r\n"
                 "  El header se edito a mano o esta danado: regenerarlo con Tools/img2flash.py.\r\n",
                 nombre, UL(crc), UL(im->crc32));
      return CARGADOR_ERR_CRC_ORIGEN;
    }
  }
  return 0;
}

static void imprimir_imagenes(const cargador_cfg_t *cfg)
{
  con_printf("Imagenes compiladas: %lu (CRC32 de los arrays controlado)\r\n", UL(cfg->n_imagenes));
  if (cfg->n_imagenes == 0u) {
    return;
  }
  con_printf("  id  nombre          medidas   datos en   bytes    CRC32\r\n");
  for (size_t i = 0u; i < cfg->n_imagenes; i++) {
    const img_desc_t *im = &cfg->imagenes[i];
    con_printf("  %2lu  %-14s  %3lux%-3lu   0x%06lX  %6lu   0x%08lX\r\n", UL(im->id), im->nombre,
               UL(im->ancho), UL(im->alto), UL(FMAP_DATOS_DIR(im->id)), UL(im->largo),
               UL(im->crc32));
  }
}

/* Espera ENTER o 's' (sigue) o 'n'/ESC (cancela). Descarta antes lo que haya
 * llegado: al abrir el puerto la terminal puede mandar basura. */
static int confirmar(const char *accion)
{
  con_descartar_entrada();
  con_printf("\r\nENTER o 's' para %s; 'n' o ESC para cancelar.\r\n", accion);
  for (;;) {
    const int c = con_leer_tecla(ESPERA_TECLA_MS);
    plat_led(((plat_ms() / 100u) % 10u) == 0u);   /* destello corto: esperando */
    if (c == '\r' || c == '\n' || c == 's' || c == 'S') {
      plat_led(true);
      con_printf("Confirmado.\r\n\r\n");
      return 0;
    }
    if (c == 'n' || c == 'N' || c == 0x1B) {
      plat_led(true);
      con_printf("Cancelado: no se escribio ni se borro nada.\r\n");
      return CARGADOR_ERR_CANCELADO;
    }
  }
}

/* ------------------------------------------------------------------ */
/* GRABAR                                                              */
/* ------------------------------------------------------------------ */

static int grabar_imagen(const img_desc_t *im)
{
  const uint32_t slot = FMAP_SLOT_DIR(im->id);
  const uint32_t datos = FMAP_DATOS_DIR(im->id);
  uint8_t cab[FMAP_CAB_BYTES];
  uint32_t crc = 0u;
  uint32_t t0;
  W25Qxx_result_t r;
  int e;

  con_printf("[%lu] %s: %lux%lu, %lu B, slot 0x%06lX\r\n", UL(im->id), im->nombre, UL(im->ancho),
             UL(im->alto), UL(im->largo), UL(slot));

  /* 1) Borrar el sector de la cabecera: desde aca el slot es invalido */
  t0 = plat_ms();
  r = W25Q_Erase(&g_flash, (uint16_t)(slot / FMAP_TAM_SECTOR), W25Q_SECTOR_4K_BYTES);
  if (r != W25QXX_OK) {
    return falla_flash(r, "borrando la cabecera", slot);
  }
  con_printf("    borrar la cabecera ............ %6lu ms\r\n", UL(plat_ms() - t0));

  /* 2) Datos, de a un sector de 4 KB alineado (WriteClean borra y programa) */
  t0 = plat_ms();
  for (uint32_t off = 0u; off < im->largo; off += FMAP_TAM_SECTOR) {
    const uint32_t n = minimo(FMAP_TAM_SECTOR, im->largo - off);
    const uint32_t dir = datos + off;
    r = W25Q_WriteClean(&g_flash, &im->datos[off], W25Q_UINT8, n, FMAP_POS(dir), FMAP_PAG(dir));
    if (r != W25QXX_OK) {
      return falla_flash(r, "escribiendo los datos", dir);
    }
  }
  con_printf("    borrar y escribir los datos ... %6lu ms (%lu sectores de 4 KB)\r\n",
             UL(plat_ms() - t0), UL(sectores_de(im->largo)));

  /* 3) Releer con 0x3B y comparar byte a byte con el original */
  t0 = plat_ms();
  e = verificar_rango(im->nombre, datos, im->datos, im->largo, &crc);
  if (e != 0) {
    return e;
  }
  con_printf("    verificar (0x3B) .............. %6lu ms, CRC32 0x%08lX %s\r\n", UL(plat_ms() - t0),
             UL(crc), (crc == im->crc32) ? "OK" : "MAL");
  if (crc != im->crc32) {
    return CARGADOR_ERR_VERIFICACION;
  }

  /* 4) Cabecera: recien ahora el slot pasa a ser valido */
  t0 = plat_ms();
  fmap_cab_armar(cab, im->id, im->ancho, im->alto, im->formato, im->largo, im->crc32);
  if (fmap_cab_validar(cab, im->id, NULL) != FMAP_CAB_VALIDA) {
    con_printf("    la cabecera armada no valida (revisar flash_map.h)\r\n");
    return CARGADOR_ERR_CABECERA;
  }
  r = W25Q_WriteClean(&g_flash, cab, W25Q_UINT8, sizeof cab, FMAP_POS(slot), FMAP_PAG(slot));
  if (r != W25QXX_OK) {
    return falla_flash(r, "escribiendo la cabecera", slot);
  }

  /* 5) Releer la cabecera */
  e = verificar_rango("cabecera", slot, cab, sizeof cab, NULL);
  if (e == CARGADOR_ERR_VERIFICACION) {
    return CARGADOR_ERR_CABECERA;
  }
  if (e != 0) {
    return e;
  }
  con_printf("    escribir y verificar cabecera . %6lu ms\r\n", UL(plat_ms() - t0));
  con_printf("    OK\r\n");
  return 0;
}

static int modo_grabar(const cargador_cfg_t *cfg)
{
  imprimir_imagenes(cfg);
  con_printf("Se van a borrar y escribir:\r\n");
  for (size_t i = 0u; i < cfg->n_imagenes; i++) {
    const img_desc_t *im = &cfg->imagenes[i];
    const uint32_t slot = FMAP_SLOT_DIR(im->id);
    const uint32_t fin = FMAP_DATOS_DIR(im->id) + sectores_de(im->largo) * FMAP_TAM_SECTOR - 1u;
    con_printf("  slot %2lu: 0x%06lX-0x%06lX (cabecera + %lu sectores de datos)\r\n", UL(im->id),
               UL(slot), UL(fin), UL(sectores_de(im->largo)));
  }
  con_printf("El resto de la Flash, incluida la mitad alta (0x800000-0xFFFFFF), no se toca.\r\n");

  if (cfg->esperar_confirmacion) {
    const int e = confirmar("grabar");
    if (e != 0) {
      return e;
    }
  }

  const uint32_t t0 = plat_ms();
  for (size_t i = 0u; i < cfg->n_imagenes; i++) {
    const int e = grabar_imagen(&cfg->imagenes[i]);
    if (e != 0) {
      return e;
    }
  }
  con_printf("Grabadas y verificadas %lu %s en %lu ms\r\n", UL(cfg->n_imagenes),
             (cfg->n_imagenes == 1u) ? "imagen" : "imagenes", UL(plat_ms() - t0));
  return 0;
}

/* ------------------------------------------------------------------ */
/* VERIFICAR                                                           */
/* ------------------------------------------------------------------ */

static int modo_verificar(const cargador_cfg_t *cfg)
{
  uint8_t raw[FMAP_CAB_BYTES];
  fmap_cab_t cab;
  uint32_t validos = 0u;
  uint32_t vacios = 0u;
  uint32_t problemas = 0u;
  uint32_t iguales = 0u;
  uint32_t distintas = 0u;
  uint32_t fallas_dual = 0u;
  W25Qxx_result_t r;
  int e;

  imprimir_imagenes(cfg);
  con_printf("No se escribe nada.\r\n\r\nSlots de la zona de imagenes:\r\n");
  for (uint32_t id = 0u; id < FMAP_SLOT_CANT; id++) {
    const uint32_t slot = FMAP_SLOT_DIR(id);
    r = leer(slot, raw, sizeof raw);
    if (r != W25QXX_OK) {
      return (int)r;
    }
    const fmap_cab_estado_t est = fmap_cab_validar(raw, id, &cab);
    if (est == FMAP_CAB_VACIA) {
      vacios++;
      continue;
    }
    if (est != FMAP_CAB_VALIDA) {
      con_printf("  slot %2lu (0x%06lX): INVALIDO: %s\r\n", UL(id), UL(slot), fmap_cab_estado_texto(est));
      problemas++;
      continue;
    }
    uint32_t crc = 0u;
    e = crc_de_slot(id, cab.largo, true, &crc);
    if (e != 0) {
      return e;
    }
    if (crc == cab.crc32_datos) {
      con_printf("  slot %2lu (0x%06lX): %lux%lu RGB565, %6lu B, CRC32 0x%08lX OK\r\n", UL(id),
                 UL(slot), UL(cab.ancho), UL(cab.alto), UL(cab.largo), UL(crc));
      validos++;
      continue;
    }
    /* CRC mal con 0x3B: con 0x03 se sabe si los datos estan danados o falla la senal */
    uint32_t crc03 = 0u;
    e = crc_de_slot(id, cab.largo, false, &crc03);
    if (e != 0) {
      return e;
    }
    if (crc03 == cab.crc32_datos) {
      con_printf("  slot %2lu (0x%06lX): %lux%lu RGB565, %6lu B: CRC32 OK con 0x03 y MAL con 0x3B\r\n"
                 "           (los datos estan; falla la lectura dual)\r\n",
                 UL(id), UL(slot), UL(cab.ancho), UL(cab.alto), UL(cab.largo));
      fallas_dual++;
    } else {
      con_printf("  slot %2lu (0x%06lX): %lux%lu RGB565, %6lu B: CRC32 0x%08lX, la cabecera dice\r\n"
                 "           0x%08lX: DATOS DANADOS\r\n",
                 UL(id), UL(slot), UL(cab.ancho), UL(cab.alto), UL(cab.largo), UL(crc03),
                 UL(cab.crc32_datos));
      problemas++;
    }
  }
  con_printf("  vacios (todo 0xFF en la cabecera): %lu de %lu\r\n", UL(vacios), UL(FMAP_SLOT_CANT));

  if (cfg->n_imagenes > 0u) {
    con_printf("\r\nImagenes compiladas contra la Flash:\r\n");
  }
  for (size_t i = 0u; i < cfg->n_imagenes; i++) {
    const img_desc_t *im = &cfg->imagenes[i];
    r = leer(FMAP_SLOT_DIR(im->id), raw, sizeof raw);
    if (r != W25QXX_OK) {
      return (int)r;
    }
    const fmap_cab_estado_t est = fmap_cab_validar(raw, im->id, &cab);
    if (est != FMAP_CAB_VALIDA) {
      con_printf("  %-14s slot %2lu: FALTA (cabecera %s)\r\n", im->nombre, UL(im->id),
                 fmap_cab_estado_texto(est));
      distintas++;
      continue;
    }
    if (cab.ancho != im->ancho || cab.alto != im->alto || cab.formato != im->formato ||
        cab.largo != im->largo || cab.crc32_datos != im->crc32) {
      con_printf("  %-14s slot %2lu: DISTINTA (en la Flash: %lux%lu, %lu B, CRC32 0x%08lX)\r\n",
                 im->nombre, UL(im->id), UL(cab.ancho), UL(cab.alto), UL(cab.largo),
                 UL(cab.crc32_datos));
      distintas++;
      continue;
    }
    e = verificar_rango(im->nombre, FMAP_DATOS_DIR(im->id), im->datos, im->largo, NULL);
    if (e == 0) {
      con_printf("  %-14s slot %2lu: IGUAL (comparada byte a byte con 0x3B)\r\n", im->nombre,
                 UL(im->id));
      iguales++;
    } else if (e == CARGADOR_ERR_LECTURA_DUAL) {
      con_printf("  %-14s slot %2lu: IGUAL con 0x03, pero la lectura dual falla\r\n", im->nombre,
                 UL(im->id));
      fallas_dual++;
    } else if (e == CARGADOR_ERR_VERIFICACION) {
      con_printf("  %-14s slot %2lu: DISTINTA\r\n", im->nombre, UL(im->id));
      distintas++;
    } else {
      return e;
    }
  }

  con_printf("\r\nResumen: %lu slots validos, %lu vacios, %lu con problemas", UL(validos), UL(vacios),
             UL(problemas));
  if (cfg->n_imagenes > 0u) {
    con_printf("; compiladas: %lu iguales, %lu distintas o faltantes", UL(iguales), UL(distintas));
  }
  con_printf("\r\n");
  if (fallas_dual > 0u) {
    con_printf("La lectura dual (0x3B) fallo %lu veces y la estandar no: revisar la senal.\r\n",
               UL(fallas_dual));
  }
  if (problemas > 0u || distintas > 0u) {
    return CARGADOR_ERR_DIFERENCIAS;
  }
  return (fallas_dual > 0u) ? CARGADOR_ERR_LECTURA_DUAL : 0;
}

/* ------------------------------------------------------------------ */
/* VOLCAR (formato del sketch viejo)                                   */
/* ------------------------------------------------------------------ */

static void sal_vaciar(void)
{
  if (s_sal_n > 0u) {
    con_escribir(s_sal, s_sal_n);
    s_sal_n = 0u;
  }
}

static void sal_poner(const char *s, size_t n)
{
  if (s_sal_n + n > sizeof s_sal) {
    sal_vaciar();
  }
  memcpy(&s_sal[s_sal_n], s, n);
  s_sal_n += n;
}

/* Un valor en decimal seguido de un punto, como Serial.print(valor) + '.' */
static void sal_valor(uint32_t v)
{
  char inv[10];
  char txt[11];
  size_t n = 0u;
  size_t k = 0u;
  do {
    inv[n++] = (char)('0' + (char)(v % 10u));
    v /= 10u;
  } while (v != 0u && n < sizeof inv);
  while (n > 0u) {
    txt[k++] = inv[--n];
  }
  txt[k++] = '.';
  sal_poner(txt, k);
}

/*
 * Mismo formato que WRITE_OR_READ != 0 del sketch viejo: "READING\n" y
 * despues franjas de 4800 bytes (10 filas de 240 px). De cada franja sale
 * cada pixel como valor RGB565 nativo en decimal seguido de '.', y un '\n'
 * despues del valor cuyo indice dentro de la franja es multiplo de 128
 * (0, 128, 256...). Se vuelcan los 'largo' bytes de la cabecera, o 115200
 * (240x240x2, lo que volcaba el viejo) si la cabecera no es valida.
 */
static int modo_volcar(const cargador_cfg_t *cfg)
{
  const uint32_t id = cfg->volcar_id;
  uint8_t raw[FMAP_CAB_BYTES];
  fmap_cab_t cab;
  uint32_t largo;
  uint32_t crc = 0u;
  W25Qxx_result_t r;

  if (id >= FMAP_SLOT_CANT) {
    con_printf("VOLCAR: el slot %lu no existe (0 a 31)\r\n", UL(id));
    return CARGADOR_ERR_CONFIG;
  }
  r = leer(FMAP_SLOT_DIR(id), raw, sizeof raw);
  if (r != W25QXX_OK) {
    return (int)r;
  }
  const fmap_cab_estado_t est = fmap_cab_validar(raw, id, &cab);
  if (est == FMAP_CAB_VALIDA) {
    largo = cab.largo;
    con_printf("Slot %lu (datos en 0x%06lX): %lux%lu RGB565, %lu B, CRC32 0x%08lX\r\n", UL(id),
               UL(FMAP_DATOS_DIR(id)), UL(cab.ancho), UL(cab.alto), UL(largo), UL(cab.crc32_datos));
  } else {
    largo = LARGO_VOLCADO_VIEJO;
    con_printf("Slot %lu: cabecera %s.\r\nSe vuelcan %lu B desde 0x%06lX, como el sketch viejo.\r\n",
               UL(id), fmap_cab_estado_texto(est), UL(largo), UL(FMAP_DATOS_DIR(id)));
  }

  s_sal_n = 0u;
  s_reintentos = 0u;
  s_silencio = true;
  con_escribir("READING\n", 8u);
  for (uint32_t off = 0u; off < largo; off += FRANJA_VOLCADO) {
    const uint32_t n = minimo(FRANJA_VOLCADO, largo - off);
    r = leer(FMAP_DATOS_DIR(id) + off, s_buf, n);
    if (r != W25QXX_OK) {
      sal_vaciar();
      s_silencio = false;
      con_printf("\r\nNo se pudo leer 0x%06lX ni con 0x3B ni con 0x03: %d %s%s\r\n",
                 UL(FMAP_DATOS_DIR(id) + off), (int)r, cargador_nombre_error((int)r),
                 hubo_timeout() ? " (TIMEOUT)" : "");
      return (int)r;
    }
    crc = fmap_crc32(crc, s_buf, n);
    for (uint32_t i = 0u; i + 1u < n; i += 2u) {
      sal_valor(((uint32_t)s_buf[i] << 8) | (uint32_t)s_buf[i + 1u]);
      if (((i / 2u) % VALORES_POR_LINEA) == 0u) {
        sal_poner("\n", 1u);
      }
    }
  }
  sal_vaciar();
  s_silencio = false;
  con_printf("\r\nVolcados %lu bytes del slot %lu, CRC32 0x%08lX\r\n", UL(largo), UL(id), UL(crc));
  if (s_reintentos > 0u) {
    con_printf("AVISO: %lu lecturas con 0x3B fallaron y se repitieron con 0x03 (los datos\r\n"
               "volcados son los de 0x03). Ver README.md, lectura dual.\r\n", UL(s_reintentos));
  }
  return 0;
}

/* ------------------------------------------------------------------ */
/* BORRAR_IMAGENES                                                     */
/* ------------------------------------------------------------------ */

static int modo_borrar(const cargador_cfg_t *cfg)
{
  if (!cfg->borrar_confirmado) {
    con_printf("BORRAR_IMAGENES sin LOADER_BORRAR_CONFIRMADO 1: no se borra nada.\r\n");
    return CARGADOR_ERR_CONFIG;
  }
  con_printf("Se va a borrar TODA la zona de imagenes: 0x%06lX-0x%06lX (%lu bloques de 64 KB).\r\n"
             "La mitad alta (0x800000-0xFFFFFF) no se toca.\r\n",
             UL(FMAP_ZONA_IMG_INICIO), UL(FMAP_ZONA_IMG_FIN - 1u), UL(BLOQUES_ZONA_IMG));
  if (cfg->esperar_confirmacion) {
    const int e = confirmar("borrar");
    if (e != 0) {
      return e;
    }
  }

  /* En orden ascendente: la cabecera de cada slot esta en su primer bloque,
   * asi que un corte nunca deja una cabecera valida con los datos borrados */
  const uint32_t t0 = plat_ms();
  uint32_t ts = t0;
  for (uint32_t b = 0u; b < BLOQUES_ZONA_IMG; b++) {
    const uint32_t dir = FMAP_ZONA_IMG_INICIO + b * FMAP_TAM_BLOQUE;
    const W25Qxx_result_t r = W25Q_Erase(&g_flash, (uint16_t)(dir / FMAP_TAM_BLOQUE), W25Q_BLOCK_64K_BYTES);
    if (r != W25QXX_OK) {
      return falla_flash(r, "borrando el bloque de 64 KB", dir);
    }
    if ((dir + FMAP_TAM_BLOQUE) % FMAP_SLOT_TAM == 0u) {
      const uint32_t slot = dir / FMAP_SLOT_TAM;
      con_printf("  slot %2lu borrado (0x%06lX-0x%06lX) %6lu ms\r\n", UL(slot), UL(FMAP_SLOT_DIR(slot)),
                 UL(FMAP_SLOT_DIR(slot) + FMAP_SLOT_TAM - 1u), UL(plat_ms() - ts));
      ts = plat_ms();
    }
  }
  con_printf("Borrado en %lu ms. Verificando que quedo todo en 0xFF...\r\n", UL(plat_ms() - t0));

  const uint32_t t1 = plat_ms();
  const int e = verificar_rango("borrado", FMAP_ZONA_IMG_INICIO, NULL,
                                FMAP_ZONA_IMG_FIN - FMAP_ZONA_IMG_INICIO, NULL);
  if (e != 0) {
    return e;
  }
  con_printf("Zona de imagenes en 0xFF (verificada con 0x3B en %lu ms)\r\n", UL(plat_ms() - t1));
  return 0;
}

/* ------------------------------------------------------------------ */

static int terminar(int e)
{
  if (e == 0) {
    con_printf("READY\r\n");
  } else {
    con_printf("CRASH!! %d %s\r\n", e, cargador_nombre_error(e));
  }
  return e;
}

int cargador_ejecutar(const cargador_cfg_t *cfg)
{
  int e;

  plat_led(true);   /* fijo mientras trabaja */
  s_silencio = false;
  if (cfg == NULL) {
    return terminar(CARGADOR_ERR_CONFIG);
  }
  banner(cfg);
  e = iniciar_flash();
  if (e == 0) {
    e = chequear_imagenes(cfg);
  }
  if (e == 0) {
    con_printf("--------------------------------------------------\r\n");
    switch (cfg->modo) {
      case CARGADOR_GRABAR:          e = modo_grabar(cfg);    break;
      case CARGADOR_VERIFICAR:       e = modo_verificar(cfg); break;
      case CARGADOR_VOLCAR:          e = modo_volcar(cfg);    break;
      case CARGADOR_BORRAR_IMAGENES: e = modo_borrar(cfg);    break;
      default:                       e = CARGADOR_ERR_CONFIG; break;
    }
  }
  return terminar(e);
}
