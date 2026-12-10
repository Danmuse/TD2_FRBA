/*
 * consola.c
 *
 * Consola por USART2 (115200 8N1). printf sale por __io_putchar (syscalls.c
 * lo declara weak) con HAL_UART_Transmit; stdout queda sin buffer para que
 * cada printf salga entero y en orden con con_escribir().
 */

#include "consola.h"

#include <stdarg.h>
#include <stdio.h>

#include "main.h"

extern UART_HandleTypeDef huart2;

#define CON_UART  (&huart2)

/* Tiempo maximo para mandar n bytes: a 115200 baudios sale ~1 byte cada
 * 87 us; el margen cubre de sobra */
static uint32_t timeout_tx(size_t n)
{
  return 10u + (uint32_t)(n / 8u);
}

void con_iniciar(void)
{
  (void)setvbuf(stdout, NULL, _IONBF, 0);
}

int __io_putchar(int ch)
{
  const uint8_t c = (uint8_t)ch;
  (void)HAL_UART_Transmit(CON_UART, &c, 1u, timeout_tx(1u));
  return ch;
}

void con_printf(const char *fmt, ...)
{
  va_list ap;
  va_start(ap, fmt);
  (void)vprintf(fmt, ap);
  va_end(ap);
}

void con_escribir(const char *s, size_t n)
{
  while (n > 0u) {
    const uint16_t parte = (n > 0x8000u) ? 0x8000u : (uint16_t)n;
    (void)HAL_UART_Transmit(CON_UART, (const uint8_t *)s, parte, timeout_tx(parte));
    s += parte;
    n -= parte;
  }
}

int con_leer_tecla(uint32_t timeout_ms)
{
  uint8_t c = 0u;
  if (HAL_UART_Receive(CON_UART, &c, 1u, timeout_ms) == HAL_OK) {
    return (int)c;
  }
  return -1;
}

void con_descartar_entrada(void)
{
  uint8_t c = 0u;
  while (HAL_UART_Receive(CON_UART, &c, 1u, 0u) == HAL_OK) {
  }
  __HAL_UART_CLEAR_OREFLAG(CON_UART);
}
