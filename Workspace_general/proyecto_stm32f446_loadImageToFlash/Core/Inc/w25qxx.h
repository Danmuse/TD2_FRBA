/*!
 * @file w25qxx.h
 * @brief Driver en C para memoria flash W25Q64 (64 Mbit) - STM32F446RETx con HAL.
 * @details Usa el periférico QUADSPI en modo de 1 línea (SPI estándar):
 *            CLK  -> PB2  (QUADSPI_CLK)
 *            /CS  -> PB6  (QUADSPI_BK1_NCS)
 *            DI   -> PC9  (QUADSPI_BK1_IO0)
 *            DO   -> PC10 (QUADSPI_BK1_IO1)
 *          /WP y /HOLD de la flash deben estar en alto (pull-up a 3,3 V).
 */

#ifndef __W25QXX_H
#define __W25QXX_H

// #include "main.h"   // Generado por CubeMX (incluye la HAL)
#include "stm32f4xx_hal.h"
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ================================ CONFIGURACIÓN ================================ */
#define W25QXX_QSPI_HANDLE  hqspi   // Handle generado por CubeMX para el QUADSPI

// Descomentar para leer por IO0 + IO1 en simultáneo (comando 0x3B): el doble de rápido.
// Funciona con el mismo cableado (DI y DO), solo cuando fastReading = true.
#define W25QXX_USE_DUAL_OUTPUT_READ
/* ============================================================================== */

// Comandos
#define W25QXX_ENABLE_RESET               0x66
#define W25QXX_RESET                      0x99
#define W25QXX_READ_ID                    0x9F
#define W25QXX_READ_FST_STATUS_REGISTER   0x05
#define W25QXX_ENABLE_READ                0x03
#define W25QXX_ENABLE_FAST_READ           0x0B
#define W25QXX_FAST_READ_DUAL_OUTPUT      0x3B
#define W25QXX_ENABLE_WRITE               0x06
#define W25QXX_ERASE_ENTIRE_CHIP          0xC7
#define W25QXX_ERASE_BLOCK_4K_BYTES       0x20
#define W25QXX_ERASE_BLOCK_32K_BYTES      0x52
#define W25QXX_ERASE_BLOCK_64K_BYTES      0xD8
#define W25QXX_PAGE_PROGRAM               0x02
#define W25QXX_POWER_DOWN                 0xB9
#define W25QXX_RELEASE_POWER_DOWN         0xAB

// Geometría (W25Q64JV)
/*
#define W25QXX_BYTES_PER_PAGE   256U
#define W25QXX_SECTOR_SIZE      4096U
#define W25QXX_BLOCKS_QTY       128U
#define W25QXX_PAGES_QTY        (W25QXX_BLOCKS_QTY * 16U * 16U)              // 32768 páginas
#define W25QXX_BYTES_QTY        (W25QXX_PAGES_QTY * W25QXX_BYTES_PER_PAGE)   // 8388608 bytes
#define W25QXX_MAX_ERASE_SIZE_TO_BLOCK_4K_QTY   2048U
#define W25QXX_MAX_ERASE_SIZE_TO_BLOCK_32K_QTY  256U
#define W25QXX_MAX_ERASE_SIZE_TO_BLOCK_64K_QTY  128U
*/

// Geometría (W25Q128JV)
#define W25QXX_BYTES_PER_PAGE   256U
#define W25QXX_SECTOR_SIZE      4096U
#define W25QXX_BLOCKS_QTY       256U
#define W25QXX_PAGES_QTY        (W25QXX_BLOCKS_QTY * 16U * 16U)
#define W25QXX_BYTES_QTY        (W25QXX_PAGES_QTY * W25QXX_BYTES_PER_PAGE)
#define W25QXX_MAX_ERASE_SIZE_TO_BLOCK_4K_QTY   4096U
#define W25QXX_MAX_ERASE_SIZE_TO_BLOCK_32K_QTY  512U
#define W25QXX_MAX_ERASE_SIZE_TO_BLOCK_64K_QTY  256U

// Timeouts en ms (máximo del datasheet + margen). La espera real termina
// apenas la flash baja el bit BUSY.
#define W25QXX_TIMEOUT_CMD            100U
#define W25QXX_TIMEOUT_PAGE_PROGRAM   10U       // tPP máx. 3 ms
#define W25QXX_TIMEOUT_SECTOR_ERASE   500U      // tSE máx. 400 ms
#define W25QXX_TIMEOUT_32KB_ERASE     2000U     // tBE1 máx. 1600 ms
#define W25QXX_TIMEOUT_64KB_ERASE     2500U     // tBE2 máx. 2000 ms
#define W25QXX_TIMEOUT_CHIP_ERASE     120000U   // tCE máx. 100 s

typedef enum {
  W25Q64xV_IQ = 0xEF4017,
  W25Q64xV_IM = 0xEF7017,
  W25Q128xV_IQ = 0xEF4018,
  W25Q128xV_IM = 0xEF7018,
  INCOMPATIBLE_MODULE = 0
} W25QXX_ID_t;

//! @brief Todos los estados y errores posibles. W25QXX_OK vale 0: "if (resultado)" detecta error.
typedef enum {
  W25QXX_OK,                  //!< Operación exitosa.
  W25QXX_UPDATE_ERR,          //!< Error de comunicación (QUADSPI) o puntero nulo.
  W25QXX_PAGE_BLOCK_INVALID,  //!< Excede el límite de páginas o bloques.
  W25QXX_OVERFLOW_INVALID,    //!< Excede el límite de bytes de la memoria.
  W25QXX_INCORRECT_MODIFIER,  //!< Modificador inválido o tamaño no múltiplo del tipo.
  W25QXX_LATCHED_INVALID,     //!< No se pudo habilitar la escritura (WEL).
  W25QXX_INCOMPATIBLE_MODULE, //!< La librería no reconoce el módulo.
  W25QXX_TIMEOUT              //!< La flash no terminó la operación en el tiempo máximo.
} W25Qxx_result_t;

typedef enum { W25Q_CHAR, W25Q_UINT8, W25Q_INT8, W25Q_UINT16, W25Q_INT16, W25Q_UINT32, W25Q_INT32, W25Q_FLOAT } W25Q_modifier_t;
typedef enum { W25Q_SECTOR_4K_BYTES, W25Q_BLOCK_32K_BYTES, W25Q_BLOCK_64K_BYTES, W25Q_ENTIRE_CHIP } W25Q_erase_t;

typedef struct {
  QSPI_HandleTypeDef *hqspi;
  W25Qxx_result_t status;
  W25QXX_ID_t deviceID;
} W25Q64xx_t;

extern W25Q64xx_t g_flash;

//! Llamar después de MX_QUADSPI_Init().
W25Qxx_result_t W25Q_Begin(W25Q64xx_t *dev);
W25Qxx_result_t W25Q_Erase(W25Q64xx_t *dev, uint16_t numSectorBlock, W25Q_erase_t eraseSize);

/*!
 * @brief Borra los sectores de 4 KB que abarca el rango y escribe los datos.
 * @warning Borra los sectores COMPLETOS: se pierde cualquier otro dato que esté en ellos.
 * @param data     Puntero al array (de cualquier tipo); el modifier indica cuál es.
 * @param size     Tamaño en BYTES (por ejemplo, sizeof(array)). Múltiplo del tamaño del tipo.
 * @note Los datos se guardan en big-endian.
 */
W25Qxx_result_t W25Q_WriteClean(W25Q64xx_t *dev, const void *data, W25Q_modifier_t modifier,
                                size_t size, uint8_t position, uint16_t startPage);

//! @param size Tamaño en BYTES (por ejemplo, sizeof(array)).
W25Qxx_result_t W25Q_Read(W25Q64xx_t *dev, void *data, W25Q_modifier_t modifier,
                          size_t size, uint8_t position, uint16_t startPage, bool fastReading);

//! true: despierta la flash (0xAB); false: la pone en bajo consumo (0xB9).
W25Qxx_result_t W25Q_PowerManagement(W25Q64xx_t *dev, bool flashPower);

W25Qxx_result_t W25Q_GetStatus(const W25Q64xx_t *dev);
W25QXX_ID_t W25Q_GetDeviceID(const W25Q64xx_t *dev);

#ifdef __cplusplus
}
#endif

#endif // __W25QXX_H
