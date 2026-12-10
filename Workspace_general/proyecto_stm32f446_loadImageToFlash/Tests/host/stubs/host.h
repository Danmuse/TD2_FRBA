/*
 * host.h
 *
 * La "placa" de las pruebas en la PC (plataforma_host.c): define hqspi como
 * MX_QUADSPI_Init, implementa plataforma.h igual que main.c y consola.h
 * guardando la salida en memoria, con teclas programadas en tiempo
 * simulado.
 */

#ifndef HOST_H
#define HOST_H

#include <setjmp.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stm32f4xx_hal.h"

extern QSPI_HandleTypeDef hqspi;

typedef struct {
  int      tecla;
  uint32_t ms;      /* cuando llega, en ms simulados desde sim_reiniciar() */
} host_tecla_t;

/* Placa recien encendida: hqspi como lo deja MX_QUADSPI_Init, g_flash como
 * al arrancar, sin salida ni teclas. No toca la Flash simulada. */
void host_reiniciar(void);
/* Vuelta de un corte de energia: sim_reencender() y host_reiniciar() */
void host_reencender(void);

void host_teclas(const host_tecla_t *teclas, size_t n);
/* Si el cargador espera una tecla que no va a llegar, longjmp aca */
extern jmp_buf *host_salto_colgado;

const char *host_salida(void);
size_t host_salida_largo(void);
void host_eco(bool eco);                /* copia la salida a stdout */

bool host_led(void);
uint32_t host_reinicios_qspi(void);     /* llamadas a plat_qspi_reiniciar */
uint32_t host_error_handler(void);      /* veces que se "llego" a Error_Handler */
uint32_t host_printf_truncados(void);

#endif /* HOST_H */
