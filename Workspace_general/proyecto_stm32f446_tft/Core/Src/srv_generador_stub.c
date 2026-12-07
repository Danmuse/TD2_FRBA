/*
 * srv_generador_stub.c
 *
 * Stub del servicio del generador (ver srv_generador.h): no toca el
 * hardware; registra cada llamada por USART2 (115200, inicializado en
 * main.c; en la Nucleo sale por el ST-LINK) con transmision bloqueante
 * corta.
 */

#include "srv_generador.h"

#include <stdarg.h>
#include <stdio.h>

#include "main.h"

extern UART_HandleTypeDef huart2;

/* Una linea de ~70 caracteres a 115200 baudios tarda ~6 ms */
#define SRV_GEN_UART_TIMEOUT_MS  20u

static bool s_encendido = false;

static void registrar(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void registrar(const char *fmt, ...)
{
  char linea[96];
  va_list ap;
  va_start(ap, fmt);
  int n = vsnprintf(linea, sizeof linea, fmt, ap);
  va_end(ap);
  if (n <= 0)
    return;
  if ((size_t)n >= sizeof linea)
    n = (int)sizeof linea - 1;
  (void)HAL_UART_Transmit(&huart2, (const uint8_t *)linea, (uint16_t)n, SRV_GEN_UART_TIMEOUT_MS);
}

const char *srv_gen_nombre_forma(srv_gen_forma_t forma)
{
  switch (forma) {
    case SRV_GEN_SENO:       return "SINE";
    case SRV_GEN_CUADRADA:   return "SQUARE";
    case SRV_GEN_TRIANGULAR: return "TRIANGLE";
    default:                 return "?";
  }
}

void srv_gen_iniciar(void)
{
  s_encendido = false;
  registrar("GEN iniciar: apagado\r\n");
}

void srv_gen_aplicar(const srv_gen_config_t *cfg)
{
  if (NULL == cfg)
    return;
  registrar("GEN aplicar: %s %lu Hz (paso x10^%u) %u mVpp %d mV%s\r\n",
            srv_gen_nombre_forma(cfg->forma), (unsigned long)cfg->frecuencia_hz,
            (unsigned)cfg->exponente, (unsigned)cfg->amplitud_mvpp, (int)cfg->offset_mv,
            s_encendido ? " (encendido)" : "");
}

void srv_gen_encender(void)
{
  s_encendido = true;
  registrar("GEN encender\r\n");
}

void srv_gen_apagar(void)
{
  s_encendido = false;
  registrar("GEN apagar\r\n");
}

bool srv_gen_encendido(void)
{
  return s_encendido;
}
