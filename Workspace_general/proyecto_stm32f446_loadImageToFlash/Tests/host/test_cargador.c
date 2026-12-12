/*
 * test_cargador.c
 *
 * Pruebas en la PC de cargador.c y flash_diag.c, con la libreria w25qxx.c
 * real sobre la W25Q128 simulada (stubs/sim_w25q128.c). Ver run.sh.
 *
 * Cada prueba arranca con un chip nuevo (todo 0xFF) y la placa recien
 * encendida. Al final de cada una se exige, ademas de lo propio:
 *  - 0 errores de protocolo en el simulador (comandos con BUSY = 1,
 *    programar sin WEL o sin borrar, cruzar paginas, modos de linea mal);
 *  - salida de la consola solo ASCII (0x20-0x7E, CR y LF);
 *  - que no se haya llegado a Error_Handler.
 */

#include <setjmp.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cargador.h"
#include "flash_map.h"
#include "host.h"
#include "plataforma.h"
#include "sim_w25q128.h"
#include "w25qxx.h"

#define N240      FMAP_LARGO_240X240
#define NHEADER   FMAP_LARGO_HEADER
#define NCHICA    (10u * 10u * 2u)

/* ------------------------------------------------------------------ */
/* Mini framework                                                      */
/* ------------------------------------------------------------------ */

static int s_fallas;          /* de la prueba en curso */
static int s_pruebas;
static int s_pruebas_mal;
static jmp_buf s_colgado;
static jmp_buf s_corte;

#define CHEQUEAR(c)        chequear((c), #c, __LINE__)
#define CHEQUEAR_INT(a, b) chequear_int((long)(a), (long)(b), #a, __LINE__)

static void chequear(bool ok, const char *txt, int linea)
{
  if (!ok) {
    if (s_fallas < 8) {
      printf("    FALLA linea %d: %s\n", linea, txt);
    }
    s_fallas++;
  }
}

static void chequear_int(long a, long b, const char *txt, int linea)
{
  if (a != b) {
    if (s_fallas < 8) {
      printf("    FALLA linea %d: %s = %ld, se esperaba %ld\n", linea, txt, a, b);
    }
    s_fallas++;
  }
}

static bool contiene(const char *txt)
{
  return strstr(host_salida(), txt) != NULL;
}

static bool salida_ascii(void)
{
  const char *s = host_salida();
  for (size_t i = 0u; i < host_salida_largo(); i++) {
    const unsigned char c = (unsigned char)s[i];
    if ((c < 0x20u || c > 0x7Eu) && c != '\r' && c != '\n') {
      printf("    caracter 0x%02X en la posicion %lu de la salida\n", (unsigned)c, (unsigned long)i);
      return false;
    }
  }
  return true;
}

static void controles_comunes(void)
{
  if (sim_stats.errores != 0u) {
    printf("    FALLA: %lu errores de protocolo en la Flash; el primero: %s\n",
           (unsigned long)sim_stats.errores, sim_stats.primer_error);
    s_fallas++;
  }
  if (host_error_handler() != 0u) {
    printf("    FALLA: se llego a Error_Handler\n");
    s_fallas++;
  }
  if (host_printf_truncados() != 0u) {
    printf("    FALLA: con_printf con un mensaje demasiado largo\n");
    s_fallas++;
  }
  if (!salida_ascii()) {
    s_fallas++;
  }
}

/* Chip nuevo en medio de una prueba: antes controla lo del anterior */
static void nuevo_chip(void)
{
  controles_comunes();
  sim_reiniciar();
  host_reiniciar();
}

static void correr(const char *nombre, void (*prueba)(void))
{
  s_fallas = 0;
  s_pruebas++;
  sim_reiniciar();
  host_reiniciar();
  host_salto_colgado = &s_colgado;
  if (setjmp(s_colgado) == 0) {
    prueba();
  } else {
    printf("    FALLA: el cargador quedo esperando una tecla que no llega\n");
    s_fallas++;
  }
  host_salto_colgado = NULL;
  controles_comunes();
  printf("%s %s\n", (s_fallas == 0) ? "OK   " : "FALLA", nombre);
  if (s_fallas != 0) {
    s_pruebas_mal++;
  }
}

static void guardar_salida(const char *archivo)
{
  FILE *f = fopen(archivo, "wb");
  if (f != NULL) {
    fwrite(host_salida(), 1u, host_salida_largo(), f);
    fclose(f);
  }
}

/* ------------------------------------------------------------------ */
/* Imagenes y ayudas                                                   */
/* ------------------------------------------------------------------ */

static uint8_t s_img_a[N240];
static uint8_t s_img_b[N240];
static uint8_t s_img_h[NHEADER];
static uint8_t s_img_h2[NHEADER];
static uint8_t s_img_chica[NCHICA];
static uint8_t s_img_max[FMAP_DATOS_MAX];

static void llenar(uint8_t *p, size_t n, uint32_t semilla)
{
  uint32_t x = semilla;
  for (size_t i = 0u; i < n; i++) {
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    p[i] = (uint8_t)(x >> 7);
  }
}

static img_desc_t imagen(uint32_t id, const char *nombre, uint32_t ancho, uint32_t alto,
                         const uint8_t *datos, uint32_t largo)
{
  img_desc_t d = {
    .id = id, .nombre = nombre, .ancho = ancho, .alto = alto, .formato = FMAP_FMT_RGB565_BE,
    .datos = datos, .largo = largo, .crc32 = fmap_crc32(0u, datos, largo)
  };
  return d;
}

static cargador_cfg_t cfg_de(cargador_modo_t modo, const img_desc_t *imgs, size_t n)
{
  cargador_cfg_t c = {
    .modo = modo, .imagenes = imgs, .n_imagenes = n, .volcar_id = 0u,
    .esperar_confirmacion = false, .borrar_confirmado = false
  };
  return c;
}

static int grabar(const img_desc_t *imgs, size_t n)
{
  const cargador_cfg_t c = cfg_de(CARGADOR_GRABAR, imgs, n);
  return cargador_ejecutar(&c);
}

static int verificar(const img_desc_t *imgs, size_t n)
{
  const cargador_cfg_t c = cfg_de(CARGADOR_VERIFICAR, imgs, n);
  return cargador_ejecutar(&c);
}

static int volcar(uint32_t id)
{
  cargador_cfg_t c = cfg_de(CARGADOR_VOLCAR, NULL, 0u);
  c.volcar_id = id;
  return cargador_ejecutar(&c);
}

static fmap_cab_estado_t estado_slot(uint32_t id, fmap_cab_t *cab)
{
  return fmap_cab_validar(sim_memoria() + FMAP_CAB_DIR(id), id, cab);
}

/* El slot tiene la imagen completa, con su cabecera valida */
static bool slot_tiene(uint32_t id, const img_desc_t *im)
{
  fmap_cab_t cab;
  if (estado_slot(id, &cab) != FMAP_CAB_VALIDA) {
    return false;
  }
  return cab.ancho == im->ancho && cab.alto == im->alto && cab.formato == im->formato &&
         cab.largo == im->largo && cab.crc32_datos == im->crc32 &&
         memcmp(sim_memoria() + FMAP_DATOS_DIR(id), im->datos, im->largo) == 0;
}

/* Programas y borrados hechos hasta ahora en el chip */
static uint32_t modificaciones(void)
{
  return sim_stats.programas + sim_stats.borrados_4k + sim_stats.borrados_32k + sim_stats.borrados_64k +
         sim_stats.borrados_chip;
}

static bool sin_cambios(void)
{
  return modificaciones() == 0u;
}

static uint8_t patron(uint32_t a)
{
  return (uint8_t)((a * 2654435761u) >> 24);
}

static void llenar_patron(void)
{
  uint8_t *m = sim_memoria();
  for (uint32_t a = 0u; a < SIM_TAM; a++) {
    m[a] = patron(a);
  }
}

static uint32_t sectores_de(uint32_t largo)
{
  return (largo + FMAP_TAM_SECTOR - 1u) / FMAP_TAM_SECTOR;
}

/* GRABAR con un corte de energia en la operacion n del tipo. Devuelve true
 * si el corte ocurrio (y deja la placa y la Flash como al volver la luz). */
static bool grabar_con_corte(const img_desc_t *imgs, size_t n_imgs, sim_op_t tipo, uint32_t n)
{
  sim_corte(tipo, n, &s_corte);
  if (setjmp(s_corte) == 0) {
    (void)grabar(imgs, n_imgs);
    sim_corte(tipo, 0u, NULL);
    return false;
  }
  host_reencender();
  return true;
}

/* El volcado con el algoritmo del sketch viejo, escrito aparte */
static char *volcado_viejo(const uint8_t *d, uint32_t largo, size_t *n)
{
  char *s = malloc(16u + (size_t)largo * 4u);
  size_t k = 0u;
  if (s == NULL) {
    exit(2);
  }
  k += (size_t)sprintf(s + k, "READING\n");
  for (uint32_t ini = 0u; ini < largo; ini += 4800u) {
    const uint32_t m = (largo - ini < 4800u) ? largo - ini : 4800u;
    for (uint32_t idx = 0u; idx < m / 2u; idx++) {
      const unsigned v = ((unsigned)d[ini + 2u * idx] << 8) | d[ini + 2u * idx + 1u];
      k += (size_t)sprintf(s + k, "%u.", v);
      if ((idx % 128u) == 0u) {
        s[k++] = '\n';
      }
    }
  }
  s[k] = '\0';
  *n = k;
  return s;
}

/* El tramo de la salida que va de "READING\n" a "\r\nVolcados" */
static bool volcado_igual(const uint8_t *d, uint32_t largo)
{
  size_t n = 0u;
  char *ref = volcado_viejo(d, largo, &n);
  const char *ini = strstr(host_salida(), "READING\n");
  const char *fin = (ini != NULL) ? strstr(ini, "\r\nVolcados") : NULL;
  const bool ok = ini != NULL && fin != NULL && (size_t)(fin - ini) == n && memcmp(ini, ref, n) == 0;
  free(ref);
  return ok;
}

/* ------------------------------------------------------------------ */
/* Pruebas                                                             */
/* ------------------------------------------------------------------ */

static void p_crc_y_cabecera(void)
{
  uint8_t cab[FMAP_CAB_BYTES];
  uint8_t mal[FMAP_CAB_BYTES];
  fmap_cab_t c;

  CHEQUEAR_INT(fmap_crc32(0u, "123456789", 9u), 0xCBF43926u);
  CHEQUEAR_INT(fmap_crc32(fmap_crc32(0u, "1234", 4u), "56789", 5u), 0xCBF43926u);
  CHEQUEAR_INT(fmap_crc32(0u, "", 0u), 0u);

  fmap_cab_armar(cab, 6u, 240u, 33u, FMAP_FMT_RGB565_BE, NHEADER, 0x12345678u);
  CHEQUEAR_INT(fmap_cab_validar(cab, 6u, &c), FMAP_CAB_VALIDA);
  CHEQUEAR(c.magic == FMAP_CAB_MAGIC && c.version == 1u && c.id == 6u && c.ancho == 240u &&
           c.alto == 33u && c.largo == NHEADER && c.crc32_datos == 0x12345678u);
  CHEQUEAR(cab[0] == 'I' && cab[1] == 'Q' && cab[2] == 'G' && cab[3] == 'I');
  CHEQUEAR_INT(fmap_cab_validar(cab, 5u, NULL), FMAP_CAB_ID_MAL);

  memset(mal, 0xFF, sizeof mal);
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_VACIA);
  memcpy(mal, cab, sizeof mal);
  mal[0] = 'X';
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_MAGIC_MAL);
  for (uint32_t i = 4u; i < FMAP_CAB_BYTES; i++) {   /* un bit cambiado en cualquier lado */
    memcpy(mal, cab, sizeof mal);
    mal[i] ^= 0x10u;
    CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_CRC_MAL);
  }
  memcpy(mal, cab, sizeof mal);
  memset(&mal[20], 0xFF, FMAP_CAB_BYTES - 20u);   /* cabecera a medio programar */
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_CRC_MAL);

  fmap_cab_armar(mal, 6u, 240u, 33u, FMAP_FMT_PAL8, NHEADER, 0u);
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_FORMATO_MAL);
  fmap_cab_armar(mal, 6u, 0u, 33u, FMAP_FMT_RGB565_BE, NHEADER, 0u);
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_MEDIDAS_MAL);
  fmap_cab_armar(mal, 6u, 321u, 33u, FMAP_FMT_RGB565_BE, NHEADER, 0u);
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_MEDIDAS_MAL);
  fmap_cab_armar(mal, 6u, 240u, 33u, FMAP_FMT_RGB565_BE, 240u * 33u * 2u - 2u, 0u);
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_MEDIDAS_MAL);
  fmap_cab_armar(mal, 6u, 240u, 33u, FMAP_FMT_RGB565_BE, FMAP_DATOS_MAX + 2u, 0u);
  CHEQUEAR_INT(fmap_cab_validar(mal, 6u, NULL), FMAP_CAB_MEDIDAS_MAL);
  fmap_cab_armar(mal, 32u, 240u, 33u, FMAP_FMT_RGB565_BE, NHEADER, 0u);
  CHEQUEAR_INT(fmap_cab_validar(mal, 32u, NULL), FMAP_CAB_ID_MAL);

  /* mapa */
  CHEQUEAR_INT(FMAP_SLOT_DIR(31) + FMAP_SLOT_TAM, FMAP_ZONA_IMG_FIN);
  CHEQUEAR_INT(FMAP_DATOS_DIR(7), 0x1C1000u);
  CHEQUEAR_INT(FMAP_POS(0x1C1234u), 0x34u);
  CHEQUEAR_INT(FMAP_PAG(0x1C1234u), 0x1C12u);
  CHEQUEAR_INT((uint32_t)FMAP_PAG(0x7FFFFFu) * 256u + FMAP_POS(0x7FFFFFu), 0x7FFFFFu);
  CHEQUEAR_INT(FMAP_BAT_OFFSET(FMAP_BAT_CANT), FMAP_LARGO_HEADER);
  CHEQUEAR_INT(FMAP_SLOT_DIR(FMAP_ID_HEADER), 0x180000u);
  CHEQUEAR_INT(FMAP_SLOT_DIR(FMAP_ID_MFRAME), 0x1C0000u);
  CHEQUEAR_INT(FMAP_SLOT_DIR(FMAP_ID_SPLASH), 0x200000u);
  CHEQUEAR_INT(FMAP_DATOS_DIR(FMAP_ID_USERSET), 0x241000u);
}

static void p_nombres_de_error(void)
{
  static const char *const lib[] = {"OK", "UPDATE_ERR", "PAGE_BLOCK_INVALID", "OVERFLOW_INVALID",
                                    "INCORRECT_MODIFIER", "LATCHED_INVALID", "INCOMPATIBLE_MODULE",
                                    "TIMEOUT"};
  for (int i = 0; i < 8; i++) {
    CHEQUEAR(strcmp(cargador_nombre_error(i), lib[i]) == 0);
  }
  CHEQUEAR_INT(W25QXX_TIMEOUT, 7);
  CHEQUEAR(strcmp(cargador_nombre_error(CARGADOR_ERR_MODELO), "MODELO") == 0);
  CHEQUEAR(strcmp(cargador_nombre_error(CARGADOR_ERR_LECTURA_DUAL), "LECTURA_DUAL") == 0);
  CHEQUEAR(strcmp(cargador_nombre_error(CARGADOR_ERR_ERROR_HANDLER), "ERROR_HANDLER") == 0);
  CHEQUEAR(strcmp(cargador_nombre_error(8), "DESCONOCIDO") == 0);
  CHEQUEAR(strcmp(cargador_nombre_error(-1), "DESCONOCIDO") == 0);
  for (int i = CARGADOR_ERR_MODELO; i <= CARGADOR_ERR_CONFIG; i++) {
    CHEQUEAR(strcmp(cargador_nombre_error(i), "DESCONOCIDO") != 0);
  }
}

/* 1. Grabar y verificar una imagen de 240x240 */
static void p_grabar_una(void)
{
  const img_desc_t a = imagen(FMAP_ID_INSTR, "INSTR", 240u, 240u, s_img_a, N240);
  char txt[64];

  CHEQUEAR_INT(grabar(&a, 1u), 0);
  guardar_salida("salida_grabar.txt");
  CHEQUEAR(slot_tiene(0u, &a));
  CHEQUEAR(contiene("READY\r\n"));
  CHEQUEAR(contiene("ID JEDEC 0xEF4018 -> W25Q128JV-IQ/JQ, 16 MB"));
  CHEQUEAR(contiene("SR1 = 0x00") && contiene("SR2 = 0x02") && contiene("SR3 = 0x60"));
  CHEQUEAR(contiene("QE=1"));
  snprintf(txt, sizeof txt, "CRC32 0x%08lX OK", (unsigned long)a.crc32);
  CHEQUEAR(contiene(txt));
  CHEQUEAR(contiene("mitad alta (0x800000-0xFFFFFF), no se toca"));
  /* el resto del sector de cabecera y del ultimo sector de datos en 0xFF */
  const uint8_t *m = sim_memoria();
  bool ff = true;
  for (uint32_t i = FMAP_CAB_BYTES; i < FMAP_TAM_SECTOR; i++) {
    ff = ff && m[FMAP_CAB_DIR(0) + i] == 0xFFu;
  }
  for (uint32_t i = N240; i < sectores_de(N240) * FMAP_TAM_SECTOR; i++) {
    ff = ff && m[FMAP_DATOS_DIR(0) + i] == 0xFFu;
  }
  CHEQUEAR(ff);
  /* 1 borrado de cabecera + 29 de datos + el de la cabecera dentro de WriteClean */
  CHEQUEAR_INT(sim_stats.borrados_4k, 1u + sectores_de(N240) + 1u);
  CHEQUEAR_INT(sim_stats.programas, (N240 + 255u) / 256u + 1u);
  CHEQUEAR_INT(sim_stats.lecturas_03, 0u);           /* todo bien con 0x3B */
  CHEQUEAR_INT(sim_stats.lecturas_3b, sectores_de(N240) + 1u);
  CHEQUEAR(sim_stats.dir_mod_min == FMAP_SLOT_DIR(0) &&
           sim_stats.dir_mod_max == FMAP_DATOS_DIR(0) + sectores_de(N240) * FMAP_TAM_SECTOR - 1u);
  CHEQUEAR(host_led());   /* fijo: termino de trabajar (main.c despues parpadea) */
}

/* 2. Fuera de los sectores de cada imagen no cambia ni un byte */
static void p_no_pisa_nada(void)
{
  const img_desc_t imgs[] = {
    imagen(3u, "SIG", 240u, 240u, s_img_a, N240),
    imagen(6u, "HEADER", 240u, 33u, s_img_h, NHEADER),
    imagen(30u, "CHICA", 10u, 10u, s_img_chica, NCHICA),
    imagen(31u, "MAXIMA", 320u, 320u, s_img_max, FMAP_DATOS_MAX),
  };
  const size_t n = sizeof imgs / sizeof imgs[0];
  uint8_t cabs[4][FMAP_CAB_BYTES];
  uint32_t malos = 0u;

  llenar_patron();
  CHEQUEAR_INT(grabar(imgs, n), 0);
  for (size_t i = 0u; i < n; i++) {
    CHEQUEAR(slot_tiene(imgs[i].id, &imgs[i]));
    fmap_cab_armar(cabs[i], imgs[i].id, imgs[i].ancho, imgs[i].alto, imgs[i].formato, imgs[i].largo,
                   imgs[i].crc32);
  }
  const uint8_t *m = sim_memoria();
  for (uint32_t a = 0u; a < SIM_TAM; a++) {
    uint8_t esperado = patron(a);
    for (size_t i = 0u; i < n; i++) {
      const uint32_t slot = FMAP_SLOT_DIR(imgs[i].id);
      const uint32_t datos = FMAP_DATOS_DIR(imgs[i].id);
      const uint32_t fin = datos + sectores_de(imgs[i].largo) * FMAP_TAM_SECTOR;
      if (a >= slot && a < datos) {
        esperado = (a - slot < FMAP_CAB_BYTES) ? cabs[i][a - slot] : 0xFFu;
      } else if (a >= datos && a < fin) {
        esperado = (a - datos < imgs[i].largo) ? imgs[i].datos[a - datos] : 0xFFu;
      }
    }
    if (m[a] != esperado) {
      if (malos < 3u) {
        printf("    0x%06lX: 0x%02X, se esperaba 0x%02X\n", (unsigned long)a, (unsigned)m[a],
               (unsigned)esperado);
      }
      malos++;
    }
  }
  CHEQUEAR_INT(malos, 0u);
  CHEQUEAR(sim_stats.dir_mod_max == FMAP_ZONA_IMG_FIN - 1u);   /* la MAXIMA llega justo al final */
  CHEQUEAR(sim_stats.dir_mod_max < FMAP_ZONA_RESERVADA);
}

/* 3a. Cortes de energia en los puntos clave, con una imagen vieja valida en
 * el slot: nunca queda valida una cabecera con datos que no son los suyos */
static void p_cortes_puntuales(void)
{
  const img_desc_t vieja = imagen(0u, "VIEJA", 240u, 240u, s_img_b, N240);
  const img_desc_t nueva = imagen(0u, "NUEVA", 240u, 240u, s_img_a, N240);
  const uint32_t sect = sectores_de(N240);
  const uint32_t pags = (N240 + 255u) / 256u;
  const struct {
    sim_op_t    tipo;
    uint32_t    n;
    bool        valida;
    const char *que;
  } casos[] = {
    {SIM_OP_BORRADO,  1u,          false, "borrando la cabecera"},
    {SIM_OP_BORRADO,  2u,          false, "borrando el primer sector de datos"},
    {SIM_OP_PROGRAMA, pags / 2u,   false, "a mitad de los datos"},
    {SIM_OP_PROGRAMA, pags,        false, "en la ultima pagina de datos"},
    {SIM_OP_LECTURA,  1u,          false, "verificando los datos"},
    {SIM_OP_BORRADO,  sect + 2u,   false, "borrando el sector de la cabecera en WriteClean"},
    {SIM_OP_PROGRAMA, pags + 1u,   false, "a mitad de la cabecera"},
    {SIM_OP_LECTURA,  sect + 1u,   true,  "verificando la cabecera"},
  };

  for (size_t i = 0u; i < sizeof casos / sizeof casos[0]; i++) {
    const int f0 = s_fallas;
    nuevo_chip();
    CHEQUEAR_INT(grabar(&vieja, 1u), 0);
    CHEQUEAR(slot_tiene(0u, &vieja));
    CHEQUEAR(grabar_con_corte(&nueva, 1u, casos[i].tipo, casos[i].n));
    if (casos[i].valida) {
      CHEQUEAR(slot_tiene(0u, &nueva));
    } else {
      CHEQUEAR(estado_slot(0u, NULL) != FMAP_CAB_VALIDA);
    }
    /* se vuelve a correr y queda bien */
    CHEQUEAR_INT(grabar(&nueva, 1u), 0);
    CHEQUEAR(slot_tiene(0u, &nueva));
    if (s_fallas != f0) {
      printf("    (corte %s)\n", casos[i].que);
    }
  }
}

/* 3b. Corte en CADA programa, borrado y lectura de una grabacion: el slot
 * queda invalido o con la imagen nueva completa; los otros slots, intactos */
static void p_cortes_barrido(void)
{
  const img_desc_t vieja = imagen(6u, "VIEJA", 240u, 33u, s_img_h2, NHEADER);
  const img_desc_t nueva = imagen(6u, "NUEVA", 240u, 33u, s_img_h, NHEADER);
  const img_desc_t otra = imagen(5u, "OTRA", 10u, 10u, s_img_chica, NCHICA);
  const img_desc_t previas[] = {vieja, otra};
  const sim_op_t tipos[] = {SIM_OP_PROGRAMA, SIM_OP_BORRADO, SIM_OP_LECTURA};
  uint32_t cortes = 0u;
  uint32_t validos = 0u;

  for (size_t t = 0u; t < 3u; t++) {
    for (uint32_t n = 1u; n < 1000u; n++) {
      nuevo_chip();
      CHEQUEAR_INT(grabar(previas, 2u), 0);
      if (!grabar_con_corte(&nueva, 1u, tipos[t], n)) {
        CHEQUEAR(slot_tiene(6u, &nueva));   /* ya no hubo corte: termino bien */
        break;
      }
      cortes++;
      const bool valido = estado_slot(6u, NULL) == FMAP_CAB_VALIDA;
      validos += valido ? 1u : 0u;
      CHEQUEAR(!valido || slot_tiene(6u, &nueva));
      CHEQUEAR(!slot_tiene(6u, &vieja));
      CHEQUEAR(slot_tiene(5u, &otra));
    }
  }
  /* 80 programas (79 de datos + cabecera), 7 borrados y 6 lecturas */
  CHEQUEAR_INT(cortes, 80u + 7u + 6u);
  CHEQUEAR_INT(validos, 1u);   /* solo cortando en la lectura de la cabecera */
  printf("    %lu cortes probados\n", (unsigned long)cortes);
}

/* 4a. ID que la libreria no conoce: no se escribe nada */
static void p_id_incompatible(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  sim_jedec(0xC84018u);
  CHEQUEAR_INT(grabar(&a, 1u), W25QXX_INCOMPATIBLE_MODULE);
  CHEQUEAR(contiene("ID JEDEC 0xC84018 -> fabricante desconocido"));
  CHEQUEAR(contiene("CRASH!! 6 INCOMPATIBLE_MODULE"));
  CHEQUEAR(sin_cambios());

  nuevo_chip();
  sim_ausente(true);
  CHEQUEAR_INT(grabar(&a, 1u), W25QXX_INCOMPATIBLE_MODULE);
  CHEQUEAR(contiene("0xFFFFFF -> sin respuesta"));
  CHEQUEAR(contiene("La Flash no responde"));
  CHEQUEAR(sin_cambios());
}

/* 4b. W25Q64: la libreria la acepta, pero el mapa es de 16 MB */
static void p_w25q64(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  sim_jedec(0xEF4017u);
  CHEQUEAR_INT(grabar(&a, 1u), CARGADOR_ERR_MODELO);
  CHEQUEAR(contiene("W25Q64JV-IQ/JQ, 8 MB"));
  CHEQUEAR(contiene("CRASH!! 20 MODELO"));
  CHEQUEAR(sin_cambios());
}

/* 4c. La Flash no baja BUSY: error 1 con TIMEOUT, recuperacion y reintento */
static void p_timeout(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  sim_falla_busy_colgado(3u);   /* 1 = cabecera, 2 = primer sector, 3 = primera pagina */
  CHEQUEAR_INT(grabar(&a, 1u), W25QXX_UPDATE_ERR);
  CHEQUEAR(contiene("ERROR escribiendo los datos en 0x001000"));
  CHEQUEAR(contiene("informo TIMEOUT"));
  CHEQUEAR(contiene("Flash: SR1 = 0x00"));      /* el reset de la recuperacion la libero */
  CHEQUEAR(contiene("CRASH!! 1 UPDATE_ERR"));
  CHEQUEAR_INT(hqspi.State, HAL_QSPI_STATE_READY);
  CHEQUEAR(host_reinicios_qspi() >= 1u);
  CHEQUEAR(sim_stats.resets >= 2u);
  CHEQUEAR(estado_slot(0u, NULL) != FMAP_CAB_VALIDA);
  /* RESET de la placa y otra vez */
  host_reiniciar();
  CHEQUEAR_INT(grabar(&a, 1u), 0);
  CHEQUEAR(slot_tiene(0u, &a));
}

/* 4d. Hallazgos de la libreria: un timeout llega como UPDATE_ERR, deja la
 * HAL en ERROR y W25Q_Begin dice INCOMPATIBLE_MODULE hasta reiniciar */
static void p_timeout_libreria(void)
{
  uint8_t b[16];
  sim_falla_busy_colgado(1u);
  CHEQUEAR_INT(W25Q_Begin(&g_flash), W25QXX_OK);
  CHEQUEAR_INT(W25Q_Erase(&g_flash, 10u, W25Q_SECTOR_4K_BYTES), W25QXX_UPDATE_ERR);  /* no TIMEOUT */
  CHEQUEAR((HAL_QSPI_GetError(&hqspi) & HAL_QSPI_ERROR_TIMEOUT) != 0u);
  CHEQUEAR_INT(hqspi.State, HAL_QSPI_STATE_ERROR);      /* HAL_QSPI_Abort no lo saco */
  CHEQUEAR_INT(W25Q_Read(&g_flash, b, W25Q_UINT8, sizeof b, 0u, 0u, false), W25QXX_UPDATE_ERR);
  CHEQUEAR_INT(W25Q_Begin(&g_flash), W25QXX_INCOMPATIBLE_MODULE);
  CHEQUEAR_INT(W25Q_Read(&g_flash, b, W25Q_UINT8, sizeof b, 0u, 0u, false), W25QXX_INCOMPATIBLE_MODULE);
  /* la recuperacion del cargador */
  plat_qspi_reiniciar();
  CHEQUEAR_INT(W25Q_Begin(&g_flash), W25QXX_OK);
  CHEQUEAR_INT(W25Q_Read(&g_flash, b, W25Q_UINT8, sizeof b, 0u, 0u, true), W25QXX_OK);
}

/* 4e. Un bit que no se programa: VERIFICACION y la cabecera no se escribe */
static void p_bit_pegado(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  uint32_t off = 5000u;
  while (s_img_a[off] == 0xFFu) {
    off++;
  }
  sim_falla_bits_en_uno(FMAP_DATOS_DIR(0) + off, (uint8_t)~s_img_a[off]);
  CHEQUEAR_INT(grabar(&a, 1u), CARGADOR_ERR_VERIFICACION);
  CHEQUEAR(contiene("con 0x3B difiere el byte"));
  CHEQUEAR(contiene("con 0x03 tambien difiere"));
  CHEQUEAR(contiene("CRASH!! 21 VERIFICACION"));
  CHEQUEAR(estado_slot(0u, NULL) == FMAP_CAB_VACIA);
}

/* 4f. Solo la lectura dual lee mal: LECTURA_DUAL */
static void p_lectura_dual(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  sim_falla_dual(FMAP_DATOS_DIR(0) + 7000u, FMAP_DATOS_DIR(0) + 7001u, 0x01u);
  CHEQUEAR_INT(grabar(&a, 1u), CARGADOR_ERR_LECTURA_DUAL);
  CHEQUEAR(contiene("el bloque 0x002000 esta bien"));
  CHEQUEAR(contiene("CRASH!! 22 LECTURA_DUAL"));
  CHEQUEAR(estado_slot(0u, NULL) == FMAP_CAB_VACIA);
  CHEQUEAR(sim_stats.lecturas_03 == 1u);
}

/* 4g. La cabecera no se graba bien: CABECERA */
static void p_cabecera_danada(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  sim_falla_bits_en_uno(FMAP_CAB_DIR(0) + 4u, 0x80u);
  CHEQUEAR_INT(grabar(&a, 1u), CARGADOR_ERR_CABECERA);
  CHEQUEAR(contiene("CRASH!! 24 CABECERA"));
  CHEQUEAR(estado_slot(0u, NULL) != FMAP_CAB_VALIDA);
}

/* 4h. Timeout de la HAL al leer con 0x3B: VOLCAR reintenta con 0x03 */
static void p_falla_hal_al_leer(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  CHEQUEAR_INT(grabar(&a, 1u), 0);

  host_reiniciar();
  sim_falla_lectura(0x3Bu, FMAP_DATOS_DIR(0));
  CHEQUEAR_INT(volcar(0u), 0);
  CHEQUEAR(volcado_igual(s_img_a, N240));   /* el aviso no se mete en el volcado */
  CHEQUEAR(contiene("AVISO: 1 lecturas con 0x3B fallaron y se repitieron con 0x03"));
  CHEQUEAR(host_reinicios_qspi() == 1u);

  /* en la verificacion de GRABAR se informa como LECTURA_DUAL */
  host_reiniciar();
  sim_falla_lectura(0x3Bu, FMAP_DATOS_DIR(0));
  CHEQUEAR_INT(grabar(&a, 1u), CARGADOR_ERR_LECTURA_DUAL);
  CHEQUEAR(contiene("(TIMEOUT)"));
  CHEQUEAR(estado_slot(0u, NULL) == FMAP_CAB_VACIA);
}

/* 4i. La HAL queda trabada en el primer comando de W25Q_Begin: el cargador
 * reinicia el QUADSPI, repite W25Q_Begin y sigue (no culpa al chip) */
static void p_hal_trabada_al_arrancar(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  sim_falla_hal(SIM_HAL_COMMAND, 1u);
  CHEQUEAR_INT(grabar(&a, 1u), 0);
  CHEQUEAR(contiene("el QUADSPI quedo trabado al arrancar (TIMEOUT); se reinicio y se repite W25Q_Begin"));
  CHEQUEAR(contiene("ID JEDEC 0xEF4018 -> W25Q128JV-IQ/JQ, 16 MB"));
  CHEQUEAR(!contiene("no reconoce"));
  CHEQUEAR(host_reinicios_qspi() == 1u);
  CHEQUEAR(slot_tiene(0u, &a));

  /* con un ID desconocido el reintento tambien falla, y ahi si es el chip */
  nuevo_chip();
  sim_jedec(0xC84018u);
  sim_falla_hal(SIM_HAL_COMMAND, 1u);
  CHEQUEAR_INT(grabar(&a, 1u), W25QXX_INCOMPATIBLE_MODULE);
  CHEQUEAR(contiene("se repite W25Q_Begin"));
  CHEQUEAR(contiene("la libreria no reconoce este ID"));
  CHEQUEAR(sin_cambios());
}

/* 5. VERIFICAR: nunca escribe y encuentra cada problema */
static void p_verificar(void)
{
  const img_desc_t a = imagen(0u, "INSTR", 240u, 240u, s_img_a, N240);
  const img_desc_t h = imagen(6u, "HEADER", 240u, 33u, s_img_h, NHEADER);
  const img_desc_t dos[] = {a, h};
  const img_desc_t b_en_0 = imagen(0u, "OTRA", 240u, 240u, s_img_b, N240);
  const img_desc_t chica = imagen(9u, "CHICA", 10u, 10u, s_img_chica, NCHICA);
  char txt[96];
  uint32_t mods;

  CHEQUEAR_INT(verificar(NULL, 0u), 0);   /* vacia */
  CHEQUEAR(contiene("vacios (todo 0xFF en la cabecera): 32 de 32"));
  CHEQUEAR(sin_cambios());

  CHEQUEAR_INT(grabar(dos, 2u), 0);
  mods = modificaciones();
  host_reiniciar();
  CHEQUEAR_INT(verificar(dos, 2u), 0);
  CHEQUEAR(contiene("Resumen: 2 slots validos, 30 vacios, 0 con problemas; compiladas: 2 iguales"));

  host_reiniciar();
  CHEQUEAR_INT(verificar(&b_en_0, 1u), CARGADOR_ERR_DIFERENCIAS);
  snprintf(txt, sizeof txt, "%-14s slot %2u: DISTINTA", "OTRA", 0u);
  CHEQUEAR(contiene(txt));

  host_reiniciar();
  CHEQUEAR_INT(verificar(&chica, 1u), CARGADOR_ERR_DIFERENCIAS);
  snprintf(txt, sizeof txt, "%-14s slot %2u: FALTA", "CHICA", 9u);
  CHEQUEAR(contiene(txt));

  host_reiniciar();
  sim_memoria()[FMAP_DATOS_DIR(0) + 100u] ^= 0x04u;
  CHEQUEAR_INT(verificar(NULL, 0u), CARGADOR_ERR_DIFERENCIAS);
  CHEQUEAR(contiene("DATOS DANADOS"));
  sim_memoria()[FMAP_DATOS_DIR(0) + 100u] ^= 0x04u;

  host_reiniciar();
  sim_memoria()[FMAP_CAB_DIR(6) + 13u] ^= 0x01u;
  CHEQUEAR_INT(verificar(NULL, 0u), CARGADOR_ERR_DIFERENCIAS);
  CHEQUEAR(contiene("slot  6 (0x180000): INVALIDO: CRC de la cabecera mal"));
  sim_memoria()[FMAP_CAB_DIR(6) + 13u] ^= 0x01u;

  host_reiniciar();
  sim_falla_dual(FMAP_DATOS_DIR(0) + 50000u, FMAP_DATOS_DIR(0) + 50002u, 0x40u);
  CHEQUEAR_INT(verificar(&a, 1u), CARGADOR_ERR_LECTURA_DUAL);
  CHEQUEAR(contiene("CRC32 OK con 0x03 y MAL con 0x3B"));
  CHEQUEAR(contiene("IGUAL con 0x03, pero la lectura dual falla"));
  CHEQUEAR_INT(modificaciones(), mods);   /* VERIFICAR nunca escribe */
}

/* 6. VOLCAR: la salida es la del sketch viejo, byte a byte */
static void p_volcar(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  const img_desc_t h = imagen(6u, "H", 240u, 33u, s_img_h, NHEADER);
  const img_desc_t dos[] = {a, h};
  static uint8_t ff[N240];
  char txt[80];

  CHEQUEAR_INT(grabar(dos, 2u), 0);
  host_reiniciar();
  CHEQUEAR_INT(volcar(0u), 0);
  CHEQUEAR(volcado_igual(s_img_a, N240));
  snprintf(txt, sizeof txt, "Volcados 115200 bytes del slot 0, CRC32 0x%08lX", (unsigned long)a.crc32);
  CHEQUEAR(contiene(txt));
  guardar_salida("salida_volcar.txt");

  host_reiniciar();
  CHEQUEAR_INT(volcar(6u), 0);
  CHEQUEAR(volcado_igual(s_img_h, NHEADER));

  host_reiniciar();   /* slot vacio: 115200 bytes, como el viejo */
  CHEQUEAR_INT(volcar(12u), 0);
  memset(ff, 0xFF, sizeof ff);
  CHEQUEAR(volcado_igual(ff, N240));
  CHEQUEAR(contiene("cabecera vacia"));

  host_reiniciar();
  CHEQUEAR_INT(volcar(32u), CARGADOR_ERR_CONFIG);
  CHEQUEAR(contiene("VOLCAR: el slot 32 no existe"));
}

/* 7. BORRAR_IMAGENES: la mitad baja en 0xFF y la alta intacta */
static void p_borrar(void)
{
  cargador_cfg_t c = cfg_de(CARGADOR_BORRAR_IMAGENES, NULL, 0u);
  uint32_t malos = 0u;

  llenar_patron();
  CHEQUEAR_INT(cargador_ejecutar(&c), CARGADOR_ERR_CONFIG);   /* falta borrar_confirmado */
  CHEQUEAR(sin_cambios());
  CHEQUEAR(contiene("no se borra nada"));

  host_reiniciar();
  c.borrar_confirmado = true;
  CHEQUEAR_INT(cargador_ejecutar(&c), 0);
  CHEQUEAR_INT(sim_stats.borrados_64k, 128u);
  CHEQUEAR_INT(sim_stats.borrados_4k + sim_stats.borrados_32k + sim_stats.borrados_chip, 0u);
  CHEQUEAR(contiene("slot 31 borrado (0x7C0000-0x7FFFFF)"));
  CHEQUEAR(contiene("Zona de imagenes en 0xFF"));
  const uint8_t *m = sim_memoria();
  for (uint32_t a = 0u; a < SIM_TAM; a++) {
    if (m[a] != ((a < FMAP_ZONA_RESERVADA) ? 0xFFu : patron(a))) {
      malos++;
    }
  }
  CHEQUEAR_INT(malos, 0u);
}

/* 8. Confirmacion por la consola */
static void p_confirmacion(void)
{
  const img_desc_t a = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  cargador_cfg_t c = cfg_de(CARGADOR_GRABAR, &a, 1u);
  c.esperar_confirmacion = true;
  const struct {
    host_tecla_t teclas[3];
    size_t       n;
    int          resultado;
  } casos[] = {
    {{{'\r', 3000u}}, 1u, 0},
    {{{'s', 500u}}, 1u, 0},
    {{{'S', 500u}}, 1u, 0},
    {{{'x', 500u}, {'\n', 900u}}, 2u, 0},                  /* otra tecla no hace nada */
    {{{'n', 1000u}}, 1u, CARGADOR_ERR_CANCELADO},
    {{{'N', 1000u}}, 1u, CARGADOR_ERR_CANCELADO},
    {{{0x1B, 1000u}}, 1u, CARGADOR_ERR_CANCELADO},
    {{{'n', 0u}, {'s', 2000u}}, 2u, 0},                    /* la 'n' llego antes de preguntar */
  };
  for (size_t i = 0u; i < sizeof casos / sizeof casos[0]; i++) {
    nuevo_chip();
    host_teclas(casos[i].teclas, casos[i].n);
    CHEQUEAR_INT(cargador_ejecutar(&c), casos[i].resultado);
    if (casos[i].resultado == 0) {
      CHEQUEAR(slot_tiene(0u, &a));
      CHEQUEAR(sim_stats.ms_primera_mod >= casos[i].teclas[casos[i].n - 1u].ms);
    } else {
      CHEQUEAR(sin_cambios());
      CHEQUEAR(contiene("Cancelado: no se escribio ni se borro nada"));
      CHEQUEAR(contiene("CRASH!! 26 CANCELADO"));
    }
  }

  /* BORRAR tambien pregunta */
  nuevo_chip();
  c = cfg_de(CARGADOR_BORRAR_IMAGENES, NULL, 0u);
  c.borrar_confirmado = true;
  c.esperar_confirmacion = true;
  {
    const host_tecla_t no[] = {{'n', 100u}};
    host_teclas(no, 1u);
  }
  CHEQUEAR_INT(cargador_ejecutar(&c), CARGADOR_ERR_CANCELADO);
  CHEQUEAR(sin_cambios());
}

/* La tabla de imagenes se controla antes de tocar la Flash */
static void p_tabla_invalida(void)
{
  const img_desc_t buena = imagen(0u, "A", 240u, 240u, s_img_a, N240);
  img_desc_t m[2];
  int r;

  m[0] = buena;
  m[1] = imagen(0u, "B", 10u, 10u, s_img_chica, NCHICA);       /* id repetido */
  CHEQUEAR_INT(grabar(m, 2u), CARGADOR_ERR_CONFIG);
  m[0] = buena;
  m[0].id = 32u;
  CHEQUEAR_INT(grabar(m, 1u), CARGADOR_ERR_CONFIG);
  m[0] = buena;
  m[0].formato = FMAP_FMT_PAL8;
  CHEQUEAR_INT(grabar(m, 1u), CARGADOR_ERR_CONFIG);
  m[0] = buena;
  m[0].alto = 241u;                                            /* largo < ancho x alto x 2 */
  CHEQUEAR_INT(grabar(m, 1u), CARGADOR_ERR_CONFIG);
  m[0] = imagen(1u, "X", 320u, 320u, s_img_max, FMAP_DATOS_MAX);
  m[0].largo = FMAP_DATOS_MAX + 2u;                            /* no entra en el slot */
  CHEQUEAR_INT(grabar(m, 1u), CARGADOR_ERR_CONFIG);
  m[0] = buena;
  m[0].datos = NULL;
  CHEQUEAR_INT(grabar(m, 1u), CARGADOR_ERR_CONFIG);
  m[0] = buena;
  m[0].nombre = NULL;
  CHEQUEAR_INT(grabar(m, 1u), CARGADOR_ERR_CONFIG);
  CHEQUEAR(contiene("Imagen ? (id 0): descripcion invalida"));
  m[0] = buena;
  m[0].crc32 ^= 1u;                                            /* header editado a mano */
  CHEQUEAR_INT(grabar(m, 1u), CARGADOR_ERR_CRC_ORIGEN);
  CHEQUEAR(contiene("CRASH!! 23 CRC_ORIGEN"));
  CHEQUEAR_INT(grabar(NULL, 0u), CARGADOR_ERR_CONFIG);         /* GRABAR sin imagenes */
  r = cargador_ejecutar(NULL);
  CHEQUEAR_INT(r, CARGADOR_ERR_CONFIG);
  {
    cargador_cfg_t c = cfg_de((cargador_modo_t)9, NULL, 0u);
    CHEQUEAR_INT(cargador_ejecutar(&c), CARGADOR_ERR_CONFIG);
  }
  CHEQUEAR(sin_cambios());
}

/* Varias imagenes en una sola corrida */
static void p_varias(void)
{
  const img_desc_t imgs[] = {
    imagen(0u, "INSTR", 240u, 240u, s_img_a, N240),
    imagen(6u, "HEADER", 240u, 33u, s_img_h, NHEADER),
    imagen(7u, "MFRAME", 10u, 10u, s_img_chica, NCHICA),
    imagen(1u, "INDUC", 240u, 240u, s_img_b, N240),
  };
  CHEQUEAR_INT(grabar(imgs, 4u), 0);
  for (size_t i = 0u; i < 4u; i++) {
    CHEQUEAR(slot_tiene(imgs[i].id, &imgs[i]));
  }
  CHEQUEAR(contiene("Grabadas y verificadas 4 imagenes"));
  /* y se pueden regrabar encima */
  host_reiniciar();
  CHEQUEAR_INT(grabar(imgs, 4u), 0);
  for (size_t i = 0u; i < 4u; i++) {
    CHEQUEAR(slot_tiene(imgs[i].id, &imgs[i]));
  }
}

int main(void)
{
  host_eco(getenv("ECO") != NULL);
  llenar(s_img_a, sizeof s_img_a, 0x1234567u);
  llenar(s_img_b, sizeof s_img_b, 0x7654321u);
  llenar(s_img_h, sizeof s_img_h, 0xABCDEF1u);
  llenar(s_img_h2, sizeof s_img_h2, 0x1FEDCBAu);
  llenar(s_img_chica, sizeof s_img_chica, 0x5555AAAu);
  llenar(s_img_max, sizeof s_img_max, 0x2468ACEu);

  correr("CRC-32, cabecera y mapa", p_crc_y_cabecera);
  correr("nombres de los errores", p_nombres_de_error);
  correr("1. grabar y verificar 240x240", p_grabar_una);
  correr("2. no toca nada fuera de sus sectores (16 MB)", p_no_pisa_nada);
  correr("3a. cortes de energia en los puntos clave", p_cortes_puntuales);
  correr("3b. corte en cada operacion de una grabacion", p_cortes_barrido);
  correr("4a. ID incompatible y Flash ausente", p_id_incompatible);
  correr("4b. W25Q64 rechazada", p_w25q64);
  correr("4c. timeout: error 1, recuperacion y reintento", p_timeout);
  correr("4d. libreria: timeout como UPDATE_ERR y HAL trabada", p_timeout_libreria);
  correr("4e. bit que no se programa: VERIFICACION", p_bit_pegado);
  correr("4f. solo falla la lectura dual: LECTURA_DUAL", p_lectura_dual);
  correr("4g. cabecera mal grabada: CABECERA", p_cabecera_danada);
  correr("4h. timeout de la HAL al leer con 0x3B", p_falla_hal_al_leer);
  correr("4i. HAL trabada al arrancar: reinicio y W25Q_Begin otra vez", p_hal_trabada_al_arrancar);
  correr("5. VERIFICAR", p_verificar);
  correr("6. VOLCAR igual al sketch viejo", p_volcar);
  correr("7. BORRAR_IMAGENES", p_borrar);
  correr("8. confirmacion por la consola", p_confirmacion);
  correr("tabla de imagenes invalida", p_tabla_invalida);
  correr("varias imagenes en una corrida", p_varias);

  printf("\n%d pruebas, %d con fallas\n", s_pruebas, s_pruebas_mal);
  return (s_pruebas_mal == 0) ? 0 : 1;
}
