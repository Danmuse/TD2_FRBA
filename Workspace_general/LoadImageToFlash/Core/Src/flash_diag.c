/*
 * flash_diag.c
 *
 * Diagnostico de la Flash, solo lectura (ver flash_diag.h).
 */

#include "flash_diag.h"

#include <stddef.h>

#include "consola.h"

#define DIAG_LEER_ID      0x9Fu
#define DIAG_TIMEOUT_MS   100u

/* Instruccion en 1 linea, sin direccion, n bytes de datos en 1 linea: el
 * mismo modo que usa la libreria para 0x9F y 0x05 */
static bool leer_registro(QSPI_HandleTypeDef *h, uint8_t instruccion, uint8_t *dato, uint32_t n)
{
  QSPI_CommandTypeDef cmd = {0};
  cmd.InstructionMode   = QSPI_INSTRUCTION_1_LINE;
  cmd.Instruction       = instruccion;
  cmd.AddressMode       = QSPI_ADDRESS_NONE;
  cmd.AddressSize       = QSPI_ADDRESS_24_BITS;
  cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
  cmd.DataMode          = QSPI_DATA_1_LINE;
  cmd.NbData            = n;
  cmd.DummyCycles       = 0u;
  cmd.DdrMode           = QSPI_DDR_MODE_DISABLE;
  cmd.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY;
  cmd.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;

  if (HAL_QSPI_Command(h, &cmd, DIAG_TIMEOUT_MS) != HAL_OK) {
    (void)HAL_QSPI_Abort(h);
    return false;
  }
  if (HAL_QSPI_Receive(h, dato, DIAG_TIMEOUT_MS) != HAL_OK) {
    (void)HAL_QSPI_Abort(h);
    return false;
  }
  return true;
}

bool diag_leer_jedec(QSPI_HandleTypeDef *h, uint32_t *jedec)
{
  uint8_t id[3] = {0u, 0u, 0u};
  if (!leer_registro(h, DIAG_LEER_ID, id, 3u)) {
    return false;
  }
  *jedec = ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | (uint32_t)id[2];
  return true;
}

bool diag_leer_sr(QSPI_HandleTypeDef *h, uint8_t instruccion, uint8_t *valor)
{
  return leer_registro(h, instruccion, valor, 1u);
}

diag_modelo_t diag_modelo(uint32_t jedec, const char **nombre)
{
  const char *n;
  diag_modelo_t m;

  switch (jedec) {
    case 0xEF4018u: n = "W25Q128JV-IQ/JQ, 16 MB"; m = DIAG_MODELO_W25Q128; break;
    case 0xEF7018u: n = "W25Q128JV-IM/JM, 16 MB"; m = DIAG_MODELO_W25Q128; break;
    case 0xEF4017u: n = "W25Q64JV-IQ/JQ, 8 MB";   m = DIAG_MODELO_W25Q64;  break;
    case 0xEF7017u: n = "W25Q64JV-IM/JM, 8 MB";   m = DIAG_MODELO_W25Q64;  break;
    case 0x000000u:
    case 0xFFFFFFu: n = "sin respuesta (todo en 0 o todo en 1)"; m = DIAG_MODELO_SIN_RESPUESTA; break;
    default:
      n = ((jedec >> 16) == 0xEFu) ? "Winbond, otro modelo" : "fabricante desconocido";
      m = DIAG_MODELO_OTRO;
      break;
  }
  if (nombre != NULL) {
    *nombre = n;
  }
  return m;
}

static unsigned bit(uint8_t reg, unsigned n)
{
  return ((unsigned)reg >> n) & 1u;
}

unsigned diag_imprimir_sr(uint8_t sr1, uint8_t sr2, uint8_t sr3)
{
  static const char *const fuerza[4] = {"100%", "75%", "50%", "25%"};
  const unsigned bp  = ((unsigned)sr1 >> 2) & 0x7u;
  const unsigned cmp = bit(sr2, 6);
  const unsigned qe  = bit(sr2, 1);
  const unsigned wps = bit(sr3, 2);
  const unsigned drv = ((unsigned)sr3 >> 5) & 0x3u;
  unsigned avisos = 0u;

  con_printf("  SR1 = 0x%02X: BUSY=%u WEL=%u BP2..0=%u%u%u TB=%u SEC=%u SRP=%u\r\n",
             (unsigned)sr1, bit(sr1, 0), bit(sr1, 1), bit(sr1, 4), bit(sr1, 3), bit(sr1, 2),
             bit(sr1, 5), bit(sr1, 6), bit(sr1, 7));
  con_printf("  SR2 = 0x%02X: SRL=%u QE=%u LB3..1=%u%u%u CMP=%u SUS=%u\r\n",
             (unsigned)sr2, bit(sr2, 0), qe, bit(sr2, 5), bit(sr2, 4), bit(sr2, 3), cmp,
             bit(sr2, 7));
  con_printf("  SR3 = 0x%02X: WPS=%u DRV1..0=%u%u (salida al %s)\r\n",
             (unsigned)sr3, wps, bit(sr3, 6), bit(sr3, 5), fuerza[drv]);

  if (bp == 0u && cmp == 0u) {
    con_printf("  Proteccion por BP/TB/SEC/CMP: ninguna (valores de fabrica)\r\n");
  } else {
    con_printf("  AVISO: BP=%u CMP=%u: puede haber zonas protegidas contra escritura\r\n"
               "         (tabla de proteccion del datasheet). El cargador no toca los\r\n"
               "         registros: si la grabacion falla, desprotegerla aparte.\r\n", bp, cmp);
    avisos++;
  }
  if (wps != 0u) {
    con_printf("  AVISO: WPS=1: proteccion por bloque individual. Al encender, todos los\r\n"
               "         bloques quedan bloqueados y la grabacion va a fallar.\r\n");
    avisos++;
  }
  if (qe == 0u) {
    con_printf("  AVISO: QE=0: IO2 e IO3 funcionan como /WP y /HOLD. Tienen que estar a\r\n"
               "         3,3 V: si quedaron al aire, la comunicacion falla al azar.\r\n");
    avisos++;
  } else {
    con_printf("  QE=1: IO2 e IO3 no funcionan como /WP ni /HOLD\r\n");
  }
  if (bit(sr1, 0) != 0u) {
    con_printf("  AVISO: BUSY=1: la Flash sigue ocupada con una operacion anterior\r\n");
    avisos++;
  }
  if (bit(sr2, 7) != 0u) {
    con_printf("  AVISO: SUS=1: hay un borrado o una programacion suspendidos\r\n");
    avisos++;
  }
  return avisos;
}
