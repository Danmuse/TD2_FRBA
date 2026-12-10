/*
 * stm32f4xx_hal.h (falso, solo para las pruebas en la PC)
 *
 * Lo minimo de la HAL de STM32F4 que usan w25qxx.c, flash_diag.c y
 * cargador.c, con los MISMOS nombres y valores que la HAL real
 * (stm32f4xx_hal_qspi.h y stm32f446xx.h de Drivers/). Las funciones
 * HAL_QSPI_* estan en sim_w25q128.c e imitan a las reales, incluidas sus
 * rarezas: un timeout devuelve HAL_ERROR (no HAL_TIMEOUT) y deja State en
 * ERROR, y HAL_QSPI_Abort solo actua si State tiene el bit 0x2 (BUSY).
 */

#ifndef STM32F4XX_HAL_H_FALSO
#define STM32F4XX_HAL_H_FALSO

#include <stddef.h>
#include <stdint.h>

#define HAL_MAX_DELAY  0xFFFFFFFFU

typedef enum {
  HAL_OK      = 0x00U,
  HAL_ERROR   = 0x01U,
  HAL_BUSY    = 0x02U,
  HAL_TIMEOUT = 0x03U
} HAL_StatusTypeDef;

typedef enum {
  HAL_UNLOCKED = 0x00U,
  HAL_LOCKED   = 0x01U
} HAL_LockTypeDef;

typedef enum {
  HAL_QSPI_STATE_RESET             = 0x00U,
  HAL_QSPI_STATE_READY             = 0x01U,
  HAL_QSPI_STATE_BUSY              = 0x02U,
  HAL_QSPI_STATE_BUSY_INDIRECT_TX  = 0x12U,
  HAL_QSPI_STATE_BUSY_INDIRECT_RX  = 0x22U,
  HAL_QSPI_STATE_BUSY_AUTO_POLLING = 0x42U,
  HAL_QSPI_STATE_BUSY_MEM_MAPPED   = 0x82U,
  HAL_QSPI_STATE_ABORT             = 0x08U,
  HAL_QSPI_STATE_ERROR             = 0x04U
} HAL_QSPI_StateTypeDef;

typedef struct {
  uint32_t ClockPrescaler;
  uint32_t FifoThreshold;
  uint32_t SampleShifting;
  uint32_t FlashSize;
  uint32_t ChipSelectHighTime;
  uint32_t ClockMode;
  uint32_t FlashID;
  uint32_t DualFlash;
} QSPI_InitTypeDef;

typedef struct {
  void                           *Instance;   /* sin uso: hay un solo QUADSPI simulado */
  QSPI_InitTypeDef                Init;
  volatile HAL_LockTypeDef        Lock;
  volatile HAL_QSPI_StateTypeDef  State;
  volatile uint32_t               ErrorCode;
  uint32_t                        Timeout;
} QSPI_HandleTypeDef;

typedef struct {
  uint32_t Instruction;
  uint32_t Address;
  uint32_t AlternateBytes;
  uint32_t AddressSize;
  uint32_t AlternateBytesSize;
  uint32_t DummyCycles;
  uint32_t InstructionMode;
  uint32_t AddressMode;
  uint32_t AlternateByteMode;
  uint32_t DataMode;
  uint32_t NbData;
  uint32_t DdrMode;
  uint32_t DdrHoldHalfCycle;
  uint32_t SIOOMode;
} QSPI_CommandTypeDef;

typedef struct {
  uint32_t Match;
  uint32_t Mask;
  uint32_t Interval;
  uint32_t StatusBytesSize;
  uint32_t MatchMode;
  uint32_t AutomaticStop;
} QSPI_AutoPollingTypeDef;

/* Errores (stm32f4xx_hal_qspi.h) */
#define HAL_QSPI_ERROR_NONE             0x00000000U
#define HAL_QSPI_ERROR_TIMEOUT          0x00000001U
#define HAL_QSPI_ERROR_TRANSFER         0x00000002U
#define HAL_QSPI_ERROR_DMA              0x00000004U
#define HAL_QSPI_ERROR_INVALID_PARAM    0x00000008U

#define HAL_QSPI_TIMEOUT_DEFAULT_VALUE  5000U

/* Campos de QSPI_CommandTypeDef: los valores de los bits de CCR y CR */
#define QSPI_INSTRUCTION_NONE          0x00000000U
#define QSPI_INSTRUCTION_1_LINE        0x00000100U
#define QSPI_INSTRUCTION_2_LINES       0x00000200U
#define QSPI_INSTRUCTION_4_LINES       0x00000300U

#define QSPI_ADDRESS_NONE              0x00000000U
#define QSPI_ADDRESS_1_LINE            0x00000400U
#define QSPI_ADDRESS_2_LINES           0x00000800U
#define QSPI_ADDRESS_4_LINES           0x00000C00U

#define QSPI_ADDRESS_8_BITS            0x00000000U
#define QSPI_ADDRESS_16_BITS           0x00001000U
#define QSPI_ADDRESS_24_BITS           0x00002000U
#define QSPI_ADDRESS_32_BITS           0x00003000U

#define QSPI_ALTERNATE_BYTES_NONE      0x00000000U
#define QSPI_ALTERNATE_BYTES_1_LINE    0x00004000U
#define QSPI_ALTERNATE_BYTES_2_LINES   0x00008000U
#define QSPI_ALTERNATE_BYTES_4_LINES   0x0000C000U

#define QSPI_DATA_NONE                 0x00000000U
#define QSPI_DATA_1_LINE               0x01000000U
#define QSPI_DATA_2_LINES              0x02000000U
#define QSPI_DATA_4_LINES              0x03000000U

#define QSPI_DDR_MODE_DISABLE          0x00000000U
#define QSPI_DDR_MODE_ENABLE           0x80000000U

#define QSPI_DDR_HHC_ANALOG_DELAY      0x00000000U
#define QSPI_DDR_HHC_HALF_CLK_DELAY    0x40000000U

#define QSPI_SIOO_INST_EVERY_CMD       0x00000000U
#define QSPI_SIOO_INST_ONLY_FIRST_CMD  0x10000000U

#define QSPI_MATCH_MODE_AND            0x00000000U
#define QSPI_MATCH_MODE_OR             0x00800000U

#define QSPI_AUTOMATIC_STOP_DISABLE    0x00000000U
#define QSPI_AUTOMATIC_STOP_ENABLE     0x00400000U

/* Init (lo que pone MX_QUADSPI_Init) */
#define QSPI_SAMPLE_SHIFTING_NONE      0x00000000U
#define QSPI_SAMPLE_SHIFTING_HALFCYCLE 0x00000010U
#define QSPI_CS_HIGH_TIME_1_CYCLE      0x00000000U
#define QSPI_CLOCK_MODE_0              0x00000000U
#define QSPI_FLASH_ID_1                0x00000000U
#define QSPI_DUALFLASH_DISABLE         0x00000000U

uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t Delay);

HAL_StatusTypeDef HAL_QSPI_Init(QSPI_HandleTypeDef *hqspi);
HAL_StatusTypeDef HAL_QSPI_DeInit(QSPI_HandleTypeDef *hqspi);
HAL_StatusTypeDef HAL_QSPI_Command(QSPI_HandleTypeDef *hqspi, QSPI_CommandTypeDef *cmd, uint32_t Timeout);
HAL_StatusTypeDef HAL_QSPI_Transmit(QSPI_HandleTypeDef *hqspi, uint8_t *pData, uint32_t Timeout);
HAL_StatusTypeDef HAL_QSPI_Receive(QSPI_HandleTypeDef *hqspi, uint8_t *pData, uint32_t Timeout);
HAL_StatusTypeDef HAL_QSPI_AutoPolling(QSPI_HandleTypeDef *hqspi, QSPI_CommandTypeDef *cmd,
                                       QSPI_AutoPollingTypeDef *cfg, uint32_t Timeout);
HAL_StatusTypeDef HAL_QSPI_Abort(QSPI_HandleTypeDef *hqspi);
HAL_QSPI_StateTypeDef HAL_QSPI_GetState(const QSPI_HandleTypeDef *hqspi);
uint32_t HAL_QSPI_GetError(const QSPI_HandleTypeDef *hqspi);

#endif /* STM32F4XX_HAL_H_FALSO */
