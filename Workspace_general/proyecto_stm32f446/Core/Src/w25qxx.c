/*!
 * @file w25qxx.c
 * @brief Driver en C para memoria flash W25Q64 - STM32F446RETx con HAL (QUADSPI en modo 1 línea).
 */

#include "w25qxx.h"

extern QSPI_HandleTypeDef W25QXX_QSPI_HANDLE;   // Definido por CubeMX

W25Q64xx_t g_flash = { &W25QXX_QSPI_HANDLE, W25QXX_OK, INCOMPATIBLE_MODULE };

/* ================================ Bajo nivel ================================ */

static QSPI_CommandTypeDef makeCommand(uint8_t instruction, bool hasAddress, uint32_t address,
                                       uint32_t dataMode, uint32_t nbData, uint32_t dummyCycles) {
  QSPI_CommandTypeDef cmd = {0};
  cmd.InstructionMode   = QSPI_INSTRUCTION_1_LINE;
  cmd.Instruction       = instruction;
  cmd.AddressMode       = hasAddress ? QSPI_ADDRESS_1_LINE : QSPI_ADDRESS_NONE;
  cmd.AddressSize       = QSPI_ADDRESS_24_BITS;
  cmd.Address           = address;
  cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
  cmd.DataMode          = dataMode;
  cmd.NbData            = nbData;
  cmd.DummyCycles       = dummyCycles;
  cmd.DdrMode           = QSPI_DDR_MODE_DISABLE;
  cmd.DdrHoldHalfCycle  = QSPI_DDR_HHC_ANALOG_DELAY;
  cmd.SIOOMode          = QSPI_SIOO_INST_EVERY_CMD;
  return cmd;
}

static void recoverQspi(W25Q64xx_t *dev) {
  QSPI_HandleTypeDef *h = dev->hqspi;
  if ((h->Instance->SR & QUADSPI_SR_BUSY) != 0U)  // QSPI esta ocupada
  {
    const uint32_t t0 = HAL_GetTick();
    SET_BIT(h->Instance->CR, QUADSPI_CR_ABORT);
    while (((h->Instance->CR & QUADSPI_CR_ABORT) != 0U) && ((HAL_GetTick() - t0) < 10U)) { } // Espera a que termine el Abort, o que pasen 10 ticks
  }
  (void)HAL_QSPI_DeInit(h);   // State = RESET: HAL_QSPI_Init vuelve a llamar a MspInit
  (void)HAL_QSPI_Init(h);
}

static bool isKnownDevice(W25QXX_ID_t id) {
  return id == W25Q64xV_IQ || id == W25Q64xV_IM || id == W25Q128xV_IQ || id == W25Q128xV_IM;
}

static uint32_t capacity(const W25Q64xx_t *dev) {
  return isKnownDevice(dev->deviceID) ? (1UL << ((uint32_t)dev->deviceID & 0xFFU)) : 0U;
}



static W25Qxx_result_t setStatus(W25Q64xx_t *dev, W25Qxx_result_t status) {
  dev->status = status;
  return status;
}

static bool sendCommand(W25Q64xx_t *dev, uint8_t instruction, bool hasAddress, uint32_t address,
                        uint32_t dataMode, uint32_t nbData, uint32_t dummyCycles) {
  QSPI_CommandTypeDef cmd = makeCommand(instruction, hasAddress, address, dataMode, nbData, dummyCycles);
  if (HAL_QSPI_Command(dev->hqspi, &cmd, W25QXX_TIMEOUT_CMD) != HAL_OK) {
    recoverQspi(dev);
    setStatus(dev, W25QXX_UPDATE_ERR);
    return false;
  }
  return true;
}

// Comando de un solo byte, sin dirección ni datos
static bool sendInstruction(W25Q64xx_t *dev, uint8_t instruction) {
  return sendCommand(dev, instruction, false, 0, QSPI_DATA_NONE, 0, 0);
}

static void reset(W25Q64xx_t *dev) {
  // Corrección: el original mandaba solo 0x99. Son dos comandos separados.
  sendInstruction(dev, W25QXX_ENABLE_RESET);
  sendInstruction(dev, W25QXX_RESET);
  HAL_Delay(1);  // tRST = 30 us
}

static W25QXX_ID_t readID(W25Q64xx_t *dev) {
  uint8_t id[3] = {0};
  if (!sendCommand(dev, W25QXX_READ_ID, false, 0, QSPI_DATA_1_LINE, 3, 0)) return COMUNICATION_ERR;
  if (HAL_QSPI_Receive(dev->hqspi, id, W25QXX_TIMEOUT_CMD) != HAL_OK) {
    recoverQspi(dev);
    return COMUNICATION_ERR;
  }
  uint32_t deviceID = ((uint32_t)id[0] << 16) | ((uint32_t)id[1] << 8) | id[2];

  if (deviceID == 0x000000U || deviceID == 0xFFFFFFU) return COMUNICATION_ERR;
  if (deviceID == (uint32_t)W25Q64xV_IQ) return W25Q64xV_IQ;
  if (deviceID == (uint32_t)W25Q64xV_IM) return W25Q64xV_IM;
  if (deviceID == (uint32_t)W25Q128xV_IQ) return W25Q128xV_IQ;
  if (deviceID == (uint32_t)W25Q128xV_IM) return W25Q128xV_IM;
  return INCOMPATIBLE_MODULE;
}

static bool readStatus(W25Q64xx_t *dev, uint8_t *status) {
  if (!sendCommand(dev, W25QXX_READ_FST_STATUS_REGISTER, false, 0, QSPI_DATA_1_LINE, 1, 0)) return false;
  if (HAL_QSPI_Receive(dev->hqspi, status, W25QXX_TIMEOUT_CMD) != HAL_OK) {
    recoverQspi(dev);
    setStatus(dev, W25QXX_UPDATE_ERR);
    return false;
  }
  return true;
}

// Espera por hardware (auto-polling del QUADSPI) a que el bit BUSY (SR1 bit 0) baje.

static W25Qxx_result_t waitWhileBusy(W25Q64xx_t *dev, uint32_t timeout) {
  QSPI_CommandTypeDef cmd = makeCommand(W25QXX_READ_FST_STATUS_REGISTER, false, 0, QSPI_DATA_1_LINE, 1, 0);
  QSPI_AutoPollingTypeDef cfg = {0};
  cfg.Match           = 0x00;
  cfg.Mask            = 0x01;
  cfg.MatchMode       = QSPI_MATCH_MODE_AND;
  cfg.StatusBytesSize = 1;
  cfg.Interval        = 0x10;
  cfg.AutomaticStop   = QSPI_AUTOMATIC_STOP_ENABLE;

  HAL_StatusTypeDef res = HAL_QSPI_AutoPolling(dev->hqspi, &cmd, &cfg, timeout);

  if (res != HAL_OK) {

    const bool timedOut = (HAL_QSPI_GetError(dev->hqspi) & HAL_QSPI_ERROR_TIMEOUT) != 0U;

    recoverQspi(dev);
    return setStatus(dev, timedOut ? W25QXX_TIMEOUT : W25QXX_UPDATE_ERR);
  }
  return setStatus(dev, W25QXX_OK);
}

// Habilita escritura y verifica el bit WEL (SR1 bit 1).
// No hace falta writeDisable: la flash borra WEL sola al terminar cada program/erase.
static W25Qxx_result_t writeEnable(W25Q64xx_t *dev) {
  uint8_t status = 0;
  if (!sendInstruction(dev, W25QXX_ENABLE_WRITE)) return dev->status;
  if (!readStatus(dev, &status)) return dev->status;
  return setStatus(dev, (status & 0x02) ? W25QXX_OK : W25QXX_LATCHED_INVALID);
}

static size_t modifierSize(W25Q_modifier_t modifier) {
  switch (modifier) {
    case W25Q_UINT32: case W25Q_INT32: case W25Q_FLOAT:  return 4;
    case W25Q_UINT16: case W25Q_INT16:                   return 2;
    case W25Q_CHAR:   case W25Q_UINT8: case W25Q_INT8:   return 1;
    default:                                             return 0;
  }
}

// Valida dispositivo, puntero, modificador, tamaño y rango. Devuelve la dirección absoluta.
static W25Qxx_result_t validate(W25Q64xx_t *dev, const void *data, W25Q_modifier_t modifier, size_t size,
                                uint8_t position, uint32_t startPage, uint32_t *address) {

  if (!isKnownDevice(dev->deviceID)) return setStatus(dev, W25QXX_INCOMPATIBLE_MODULE);
  if (data == NULL) return setStatus(dev, W25QXX_UPDATE_ERR);

  size_t ts = modifierSize(modifier);
  if (ts == 0 || size == 0 || (size % ts) != 0) return setStatus(dev, W25QXX_INCORRECT_MODIFIER);

  const uint32_t cap = capacity(dev);

  if (startPage >= cap / W25QXX_BYTES_PER_PAGE) return setStatus(dev, W25QXX_PAGE_BLOCK_INVALID);

  *address = startPage * W25QXX_BYTES_PER_PAGE + position;
  if (*address >= cap || size > cap - *address) return setStatus(dev, W25QXX_OVERFLOW_INVALID);
  return setStatus(dev, W25QXX_OK);
}

/* ================================ API pública ================================ */

W25Qxx_result_t W25Q_Begin(W25Q64xx_t *dev) {
  for (uint32_t i = 0; i < W25QXX_BEGIN_RETRIES; i++)
  {
    sendInstruction(dev, W25QXX_RELEASE_POWER_DOWN);   // Por si quedó en power-down
    HAL_Delay(1);
    reset(dev);
    dev->deviceID = readID(dev);
    if (dev->deviceID != COMUNICATION_ERR) break;     // respondió
    HAL_Delay(10);
  }

  if (dev->deviceID == COMUNICATION_ERR) return setStatus(dev, W25QXX_UPDATE_ERR);
  return setStatus(dev, isKnownDevice(dev->deviceID) ? W25QXX_OK : W25QXX_INCOMPATIBLE_MODULE);
}

W25Qxx_result_t W25Q_Erase(W25Q64xx_t *dev, uint16_t numSectorBlock, W25Q_erase_t eraseSize) {

  if (!isKnownDevice(dev->deviceID)) return setStatus(dev, W25QXX_INCOMPATIBLE_MODULE);
  const uint32_t cap = capacity(dev);

  uint8_t instruction;
  uint32_t address, timeout;
  switch (eraseSize) {
    case W25Q_ENTIRE_CHIP:
      if (writeEnable(dev)) return dev->status;
      if (!sendInstruction(dev, W25QXX_ERASE_ENTIRE_CHIP)) return dev->status;
      return waitWhileBusy(dev, W25QXX_TIMEOUT_CHIP_ERASE);
    case W25Q_BLOCK_64K_BYTES:
      if (numSectorBlock >= cap / 65536U) return setStatus(dev, W25QXX_OVERFLOW_INVALID);
      instruction = W25QXX_ERASE_BLOCK_64K_BYTES;
      address = (uint32_t)numSectorBlock * W25QXX_BLOCK_64K_SIZE;
      timeout = W25QXX_TIMEOUT_64KB_ERASE;
      break;
    case W25Q_BLOCK_32K_BYTES:
      if (numSectorBlock >= cap / 32768U) return setStatus(dev, W25QXX_OVERFLOW_INVALID);
      instruction = W25QXX_ERASE_BLOCK_32K_BYTES;
      address = (uint32_t)numSectorBlock * W25QXX_BLOCK_32K_SIZE;
      timeout = W25QXX_TIMEOUT_32KB_ERASE;
      break;
    case W25Q_SECTOR_4K_BYTES:
      if (numSectorBlock >= cap / W25QXX_SECTOR_SIZE) return setStatus(dev, W25QXX_OVERFLOW_INVALID);
      instruction = W25QXX_ERASE_BLOCK_4K_BYTES;
      address = (uint32_t)numSectorBlock * W25QXX_SECTOR_SIZE;
      timeout = W25QXX_TIMEOUT_SECTOR_ERASE;
      break;
    default:
      return setStatus(dev, W25QXX_INCORRECT_MODIFIER);
  }

  if (writeEnable(dev)) return dev->status;
  if (!sendCommand(dev, instruction, true, address, QSPI_DATA_NONE, 0, 0)) return dev->status;
  return waitWhileBusy(dev, timeout);
}

W25Qxx_result_t W25Q_WriteClean(W25Q64xx_t *dev, const void *data, W25Q_modifier_t modifier,
                                size_t size, uint8_t position, uint32_t startPage) {
  uint32_t address;
  if (validate(dev, data, modifier, size, position, startPage, &address)) return dev->status;
  const size_t ts = modifierSize(modifier);

  // 1) Borrar los sectores de 4 KB que abarca el rango
  uint32_t firstSector = address / W25QXX_SECTOR_SIZE;
  uint32_t lastSector  = (address + size - 1) / W25QXX_SECTOR_SIZE;
  for (uint32_t s = firstSector; s <= lastSector; s++)
    if (W25Q_Erase(dev, (uint16_t)s, W25Q_SECTOR_4K_BYTES)) return dev->status;

  // 2) Programar página por página. Cada byte se toma del dato en big-endian,
  //    así un valor puede quedar partido entre dos páginas sin perder bytes.
  const uint8_t *src = (const uint8_t *)data;
  uint8_t buffer[W25QXX_BYTES_PER_PAGE];
  size_t written = 0;

  while (written < size) {
    uint32_t pageSpace = W25QXX_BYTES_PER_PAGE - (address % W25QXX_BYTES_PER_PAGE);
    uint32_t chunk = (size - written < pageSpace) ? (uint32_t)(size - written) : pageSpace;

    for (uint32_t j = 0; j < chunk; j++) {
      size_t idx = written + j;
      size_t element = idx / ts, byteInElement = idx % ts;
      buffer[j] = src[element * ts + (ts - 1 - byteInElement)];   // Cortex-M4 es little-endian
    }

    if (writeEnable(dev)) return dev->status;
    if (!sendCommand(dev, W25QXX_PAGE_PROGRAM, true, address, QSPI_DATA_1_LINE, chunk, 0)) return dev->status;
    if (HAL_QSPI_Transmit(dev->hqspi, buffer, W25QXX_TIMEOUT_CMD) != HAL_OK) {
      recoverQspi(dev);
      return setStatus(dev, W25QXX_UPDATE_ERR);
    }
    if (waitWhileBusy(dev, W25QXX_TIMEOUT_PAGE_PROGRAM)) return dev->status;

    address += chunk;
    written += chunk;
  }
  return dev->status;
}

W25Qxx_result_t W25Q_Read(W25Q64xx_t *dev, void *data, W25Q_modifier_t modifier,
                          size_t size, uint8_t position, uint32_t startPage, bool fastReading) {
  uint32_t address;
  if (validate(dev, data, modifier, size, position, startPage, &address)) return dev->status;
  const size_t ts = modifierSize(modifier);

  uint8_t instruction = W25QXX_ENABLE_READ;
  uint32_t dataMode = QSPI_DATA_1_LINE, dummy = 0;
  if (fastReading) {
#ifdef W25QXX_USE_DUAL_OUTPUT_READ
    instruction = W25QXX_FAST_READ_DUAL_OUTPUT;
    dataMode = QSPI_DATA_2_LINES;
#else
    instruction = W25QXX_ENABLE_FAST_READ;
#endif
    dummy = 8;
  }

  // Se lee directo al buffer del usuario: sin buffers intermedios en el stack
  uint8_t *dst = (uint8_t *)data;
  if (!sendCommand(dev, instruction, true, address, dataMode, (uint32_t)size, dummy)) return dev->status;
  if (HAL_QSPI_Receive(dev->hqspi, dst, W25QXX_TIMEOUT_CMD + size / 100U) != HAL_OK) {
    recoverQspi(dev);
    return setStatus(dev, W25QXX_UPDATE_ERR);
  }

  // Big-endian (flash) -> little-endian (Cortex-M4), en el lugar
  if (ts > 1) {
    for (size_t e = 0; e < size; e += ts) {
      for (size_t i = 0; i < ts / 2; i++) {
        uint8_t tmp = dst[e + i];
        dst[e + i] = dst[e + ts - 1 - i];
        dst[e + ts - 1 - i] = tmp;
      }
    }
  }
  return dev->status;
}

W25Qxx_result_t W25Q_PowerManagement(W25Q64xx_t *dev, bool flashPower) {
  if (!sendInstruction(dev, flashPower ? W25QXX_RELEASE_POWER_DOWN : W25QXX_POWER_DOWN)) return dev->status;
  if (flashPower) HAL_Delay(1);   // tRES1 = 3 us
  return setStatus(dev, W25QXX_OK);
}

W25Qxx_result_t W25Q_GetStatus(const W25Q64xx_t *dev) { return dev->status; }
W25QXX_ID_t W25Q_GetDeviceID(const W25Q64xx_t *dev) { return dev->deviceID; }
uint32_t W25Q_GetCapacity(const W25Q64xx_t *dev) { return capacity(dev); }
