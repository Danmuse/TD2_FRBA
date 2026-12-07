/*
 * flash_diag.h
 *
 * Diagnostico de la Flash, solo lectura: ID JEDEC crudo (0x9F) y registros
 * de estado SR1/SR2/SR3 (0x05/0x35/0x15). La libreria no los expone, asi que
 * se leen con HAL_QSPI_* en el mismo modo (instruccion y datos en 1 linea).
 * Nunca escribe registros.
 */

#ifndef FLASH_DIAG_H
#define FLASH_DIAG_H

#include <stdbool.h>
#include <stdint.h>

#include "w25qxx.h"   /* HAL y QSPI_HandleTypeDef */

#define DIAG_LEER_SR1  0x05u
#define DIAG_LEER_SR2  0x35u
#define DIAG_LEER_SR3  0x15u

typedef enum {
  DIAG_MODELO_OTRO = 0,
  DIAG_MODELO_SIN_RESPUESTA,   /* 0x000000 o 0xFFFFFF                     */
  DIAG_MODELO_W25Q64,          /* 0xEF4017 / 0xEF7017: 8 MB, no sirve     */
  DIAG_MODELO_W25Q128          /* 0xEF4018 / 0xEF7018: la de la placa     */
} diag_modelo_t;

/* ID JEDEC de 24 bits (fabricante, tipo, capacidad). false si fallo el bus. */
bool diag_leer_jedec(QSPI_HandleTypeDef *h, uint32_t *jedec);

/* Un registro de estado (DIAG_LEER_SRx). false si fallo el bus. */
bool diag_leer_sr(QSPI_HandleTypeDef *h, uint8_t instruccion, uint8_t *valor);

/* Modelo y nombre para mostrar */
diag_modelo_t diag_modelo(uint32_t jedec, const char **nombre);

/* Imprime SR1..SR3 decodificados y los avisos que importan para grabar
 * (proteccion por BP/CMP, WPS, QE y /HOLD). Devuelve la cantidad de avisos. */
unsigned diag_imprimir_sr(uint8_t sr1, uint8_t sr2, uint8_t sr3);

#endif /* FLASH_DIAG_H */
