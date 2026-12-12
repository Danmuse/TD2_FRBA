/*
 * tft_img_flash.c
 *
 * Imagenes de 240x240 de la W25Q128 (ver tft_img_flash.h).
 */

#include "tft_img_flash.h"

#include <stddef.h>

#include "ili9341_gfx.h"
#include "registro.h"
#include "w25qxx.h"

/* Bytes de un bloque de lectura: 4 filas de 240 pixeles de 2 bytes */
#define BLOQUE_BYTES  (TFT_FLASH_ANCHO * TFT_FLASH_FILAS_BLOQUE * 2u)

_Static_assert((TFT_FLASH_ALTO % TFT_FLASH_FILAS_BLOQUE) == 0u,
               "TFT_FLASH_FILAS_BLOQUE tiene que dividir al alto");
_Static_assert(BLOQUE_BYTES <= 65535u, "ili9341_transmit_color recibe el tamano en un uint16_t");
_Static_assert((uint32_t)TFT_FLASH_ANCHO * TFT_FLASH_ALTO * 2u == FMAP_LARGO_240X240,
               "las imagenes de este modulo son las de 240x240 de flash_map.h");

typedef struct {
  uint8_t            id;
  const char        *nombre;
  tft_flash_estado_t estado;
  uint32_t           crc;      /* CRC-32 de los datos, segun la cabecera */
} slot_t;

static slot_t s_slots[] = {
  { FMAP_ID_INDUC,   "INDUC",   TFT_FLASH_SIN_LEER, 0u },
  { FMAP_ID_QMETER,  "QMETER",  TFT_FLASH_SIN_LEER, 0u },
  { FMAP_ID_SIG,     "SIG",     TFT_FLASH_SIN_LEER, 0u },
  { FMAP_ID_SPLASH,  "SPLASH",  TFT_FLASH_SIN_LEER, 0u },
  { FMAP_ID_USERSET, "USERSET", TFT_FLASH_SIN_LEER, 0u },
};
#define N_SLOTS  (sizeof s_slots / sizeof s_slots[0])

/* Doble buffer de lectura: uint16_t para que quede alineado como lo
 * espera ili9341_transmit_color */
static uint16_t s_buf[2][BLOQUE_BYTES / 2u];

static slot_t *buscar(uint8_t id)
{
  for (size_t i = 0u; i < N_SLOTS; ++i) {
    if (s_slots[i].id == id)
      return &s_slots[i];
  }
  return NULL;
}

/* Lectura rapida (0x3B con W25QXX_USE_DUAL_OUTPUT_READ) de n bytes desde
 * la direccion absoluta dir */
static W25Qxx_result_t leer(uint32_t dir, void *dst, size_t n)
{
  return W25Q_Read(&g_flash, dst, W25Q_UINT8, n, FMAP_POS(dir), FMAP_PAG(dir), true);
}

static void validar(slot_t *s, uint32_t capacidad)
{
  uint8_t cab[FMAP_CAB_BYTES];
  fmap_cab_t c;

  s->estado = TFT_FLASH_MALO;
  if (FMAP_SLOT_DIR(s->id) + FMAP_SLOT_TAM > capacidad) {
    registro("FLASH slot %u %s: no entra en la memoria (%lu KB)\r\n", (unsigned)s->id, s->nombre,
             (unsigned long)(capacidad / 1024u));
    return;
  }
  const W25Qxx_result_t r = leer(FMAP_CAB_DIR(s->id), cab, sizeof cab);
  if (W25QXX_OK != r) {
    registro("FLASH slot %u %s: no se pudo leer la cabecera (W25Q_Read = %d)\r\n",
             (unsigned)s->id, s->nombre, (int)r);
    return;
  }
  const fmap_cab_estado_t e = fmap_cab_validar(cab, s->id, &c);
  if (FMAP_CAB_VALIDA != e) {
    registro("FLASH slot %u %s: cabecera %s\r\n", (unsigned)s->id, s->nombre,
             fmap_cab_estado_texto(e));
    return;
  }
  if ((TFT_FLASH_ANCHO != c.ancho) || (TFT_FLASH_ALTO != c.alto) ||
      (FMAP_LARGO_240X240 != c.largo)) {
    registro("FLASH slot %u %s: mide %lux%lu (%lu bytes) y tiene que medir 240x240\r\n",
             (unsigned)s->id, s->nombre, (unsigned long)c.ancho, (unsigned long)c.alto,
             (unsigned long)c.largo);
    return;
  }
  s->crc = c.crc32_datos;
  s->estado = TFT_FLASH_OK;
  registro("FLASH slot %u %s: ok, CRC 0x%08lX\r\n", (unsigned)s->id, s->nombre,
           (unsigned long)s->crc);
}

bool tft_img_flash_iniciar(void)
{
  for (size_t i = 0u; i < N_SLOTS; ++i) {
    s_slots[i].estado = TFT_FLASH_MALO;
    s_slots[i].crc = 0u;
  }
  const W25Qxx_result_t r = W25Q_Begin(&g_flash);
  if (W25QXX_OK != r) {
    registro("FLASH: la W25Q128 no responde (W25Q_Begin = %d); se dibujan los respaldos\r\n",
             (int)r);
    return false;
  }
  const uint32_t capacidad = W25Q_GetCapacity(&g_flash);
  registro("FLASH: W25Q ID 0x%06lX, %lu KB\r\n", (unsigned long)W25Q_GetDeviceID(&g_flash),
           (unsigned long)(capacidad / 1024u));
  for (size_t i = 0u; i < N_SLOTS; ++i)
    validar(&s_slots[i], capacidad);
  return true;
}

tft_flash_estado_t tft_img_flash_estado(uint8_t id)
{
  const slot_t *s = buscar(id);
  return (NULL != s) ? s->estado : TFT_FLASH_MALO;
}

bool tft_img_flash_dibujar(ili9341_t *lcd, uint8_t id, int16_t x, int16_t y)
{
  slot_t *s = buscar(id);
  if ((NULL == lcd) || (NULL == s) || (TFT_FLASH_OK != s->estado))
    return false;
  if ((x < 0) || (y < 0) ||
      ((int32_t)x + (int32_t)TFT_FLASH_ANCHO > (int32_t)lcd->screen_size.width) ||
      ((int32_t)y + (int32_t)TFT_FLASH_ALTO > (int32_t)lcd->screen_size.height))
    return false;

  ili9341_spi_tft_set_address_rect(lcd, (uint16_t)x, (uint16_t)y,
                                   (uint16_t)(x + (int16_t)TFT_FLASH_ANCHO - 1),
                                   (uint16_t)(y + (int16_t)TFT_FLASH_ALTO - 1));
  ili9341_spi_tft_select(lcd);
  HAL_GPIO_WritePin(lcd->data_command_port, lcd->data_command_pin, __GPIO_PIN_SET__);

  /* Doble buffer: se lee un bloque mientras el DMA manda el otro. Antes de
   * lanzar un bloque se espera al DMA anterior, asi un buffer nunca se
   * escribe mientras sale (el que se lee salio dos vueltas antes). */
  uint32_t dir = FMAP_DATOS_DIR(id);
  uint32_t crc = 0u;
  W25Qxx_result_t r = W25QXX_OK;
  uint8_t b = 0u;
  for (uint32_t fila = 0u; fila < TFT_FLASH_ALTO; fila += TFT_FLASH_FILAS_BLOQUE) {
    uint16_t *buf = s_buf[b];
    r = leer(dir, buf, BLOQUE_BYTES);
    if (W25QXX_OK != r)
      break;
    crc = fmap_crc32(crc, buf, BLOQUE_BYTES);
    ili9341_transmit_wait(lcd);
    ili9341_transmit_color(lcd, (uint16_t)BLOQUE_BYTES, buf, ibNo);
    dir += BLOQUE_BYTES;
    b ^= 1u;
  }
  ili9341_transmit_wait(lcd);
  ili9341_spi_tft_release(lcd);

  if (W25QXX_OK != r) {
    s->estado = TFT_FLASH_MALO;
    registro("FLASH slot %u %s: fallo la lectura en 0x%06lX (W25Q_Read = %d); se usa el respaldo\r\n",
             (unsigned)s->id, s->nombre, (unsigned long)dir, (int)r);
    return false;
  }
  if (crc != s->crc) {
    s->estado = TFT_FLASH_MALO;
    registro("FLASH slot %u %s: CRC de los datos 0x%08lX y la cabecera dice 0x%08lX; se usa el respaldo\r\n",
             (unsigned)s->id, s->nombre, (unsigned long)crc, (unsigned long)s->crc);
    return false;
  }
  return true;
}
