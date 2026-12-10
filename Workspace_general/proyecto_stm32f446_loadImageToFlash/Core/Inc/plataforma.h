/*
 * plataforma.h
 *
 * Lo que el cargador necesita de la placa. En el STM32 lo implementa main.c
 * (USER CODE 4); en la PC, el stub de Tests/host.
 */

#ifndef PLATAFORMA_H
#define PLATAFORMA_H

#include <stdbool.h>
#include <stdint.h>

/* Milisegundos desde el arranque (HAL_GetTick) */
uint32_t plat_ms(void);

/* LED_STATUS (PA1); en la Nucleo, tambien LD2 (PA5) */
void plat_led(bool encendido);

/*
 * Deja el QUADSPI como recien configurado por CubeMX: pide un abort por
 * registro, lo resetea por RCC y llama a MX_QUADSPI_Init(). Hace falta
 * despues de un timeout: la HAL queda en estado ERROR, HAL_QSPI_Abort no hace
 * nada en ese estado y todas las llamadas siguientes devolverian HAL_BUSY.
 * Despues hay que llamar a W25Q_Begin().
 */
void plat_qspi_reiniciar(void);

#endif /* PLATAFORMA_H */
