/*
 * registro.c
 *
 * Registro de texto por USART2 (ver registro.h).
 */

#include "registro.h"

#include <stdarg.h>
#include <stdio.h>

#include "main.h"

extern UART_HandleTypeDef huart2;

/* Una linea de 120 caracteres a 115200 baudios tarda ~10,4 ms */
#define REGISTRO_TIMEOUT_MS  20u

void registro(const char *fmt, ...)
{
  char linea[REGISTRO_LINEA_MAX + 1u];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(linea, sizeof linea, fmt, ap);
  va_end(ap);
  if (n <= 0)
    return;
  if ((size_t)n >= sizeof linea)
    n = (int)sizeof linea - 1;
  (void)HAL_UART_Transmit(&huart2, (const uint8_t *)linea, (uint16_t)n, REGISTRO_TIMEOUT_MS);
}
