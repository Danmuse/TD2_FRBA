/*
 * plataforma_host.c
 *
 * La "placa" de las pruebas en la PC (ver host.h): plataforma.h y
 * consola.h, con la misma logica que main.c y consola.c pero sobre el
 * simulador de la Flash.
 */

#include "host.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "consola.h"
#include "plataforma.h"
#include "sim_w25q128.h"
#include "w25qxx.h"

#define MAX_TECLAS        16u
#define ESPERA_MAXIMA_MS  120000u   /* esperando una tecla que no llega */

QSPI_HandleTypeDef hqspi;
jmp_buf *host_salto_colgado;

static char *s_sal;
static size_t s_n;
static size_t s_cap;
static bool s_eco;
static host_tecla_t s_teclas[MAX_TECLAS];
static size_t s_nt;
static size_t s_it;
static uint32_t s_esperado_ms;
static bool s_led;
static uint32_t s_reinicios;
static uint32_t s_error_handler;
static uint32_t s_truncados;

/* Lo mismo que MX_QUADSPI_Init de main.c */
static void mx_quadspi_init(void)
{
  hqspi.Instance = NULL;
  hqspi.Init.ClockPrescaler = 3;
  hqspi.Init.FifoThreshold = 1;
  hqspi.Init.SampleShifting = QSPI_SAMPLE_SHIFTING_HALFCYCLE;
  hqspi.Init.FlashSize = 23;
  hqspi.Init.ChipSelectHighTime = QSPI_CS_HIGH_TIME_1_CYCLE;
  hqspi.Init.ClockMode = QSPI_CLOCK_MODE_0;
  hqspi.Init.FlashID = QSPI_FLASH_ID_1;
  hqspi.Init.DualFlash = QSPI_DUALFLASH_DISABLE;
  if (HAL_QSPI_Init(&hqspi) != HAL_OK) {
    s_error_handler++;   /* en la placa: Error_Handler() */
  }
}

void host_reiniciar(void)
{
  memset(&hqspi, 0, sizeof hqspi);
  g_flash.status = W25QXX_OK;              /* valores iniciales de w25qxx.c */
  g_flash.deviceID = INCOMPATIBLE_MODULE;
  mx_quadspi_init();
  s_n = 0u;
  if (s_sal != NULL) {
    s_sal[0] = '\0';
  }
  s_nt = 0u;
  s_it = 0u;
  s_esperado_ms = 0u;
  s_led = false;
  s_reinicios = 0u;
  s_error_handler = 0u;
  s_truncados = 0u;
}

void host_reencender(void)
{
  sim_reencender();
  host_reiniciar();
}

void host_teclas(const host_tecla_t *teclas, size_t n)
{
  if (n > MAX_TECLAS) {
    n = MAX_TECLAS;
  }
  memcpy(s_teclas, teclas, n * sizeof teclas[0]);
  s_nt = n;
  s_it = 0u;
  s_esperado_ms = 0u;
}

const char *host_salida(void) { return (s_sal != NULL) ? s_sal : ""; }
size_t host_salida_largo(void) { return s_n; }
void host_eco(bool eco) { s_eco = eco; }
bool host_led(void) { return s_led; }
uint32_t host_reinicios_qspi(void) { return s_reinicios; }
uint32_t host_error_handler(void) { return s_error_handler; }
uint32_t host_printf_truncados(void) { return s_truncados; }

static void agregar(const char *s, size_t n)
{
  if (s_n + n + 1u > s_cap) {
    s_cap = (s_n + n + 1u) * 2u;
    s_sal = realloc(s_sal, s_cap);
    if (s_sal == NULL) {
      fprintf(stderr, "sin memoria para la salida\n");
      exit(2);
    }
  }
  memcpy(&s_sal[s_n], s, n);
  s_n += n;
  s_sal[s_n] = '\0';
  if (s_eco) {
    fwrite(s, 1u, n, stdout);
  }
}

/* ---- consola.h ---- */

void con_iniciar(void)
{
}

void con_printf(const char *fmt, ...)
{
  char tmp[2048];
  va_list ap;
  va_start(ap, fmt);
  const int k = vsnprintf(tmp, sizeof tmp, fmt, ap);
  va_end(ap);
  if (k < 0) {
    s_truncados++;
    return;
  }
  size_t n = (size_t)k;
  if (n >= sizeof tmp) {
    s_truncados++;
    n = sizeof tmp - 1u;
  }
  agregar(tmp, n);
}

void con_escribir(const char *s, size_t n)
{
  agregar(s, n);
}

int con_leer_tecla(uint32_t timeout_ms)
{
  const uint64_t ahora = sim_us();
  if (s_it < s_nt) {
    const uint64_t llega = (uint64_t)s_teclas[s_it].ms * 1000u;
    if (llega <= ahora + (uint64_t)timeout_ms * 1000u) {
      if (llega > ahora) {
        sim_avanzar_us(llega - ahora);
      }
      s_esperado_ms = 0u;
      return s_teclas[s_it++].tecla;
    }
  }
  sim_avanzar_us((uint64_t)timeout_ms * 1000u);
  if (s_it >= s_nt) {
    s_esperado_ms += timeout_ms;
    if (s_esperado_ms > ESPERA_MAXIMA_MS) {
      if (host_salto_colgado == NULL) {
        fprintf(stderr, "el cargador espera una tecla que no llega\n");
        exit(2);
      }
      longjmp(*host_salto_colgado, 1);
    }
  }
  return -1;
}

void con_descartar_entrada(void)
{
  while (s_it < s_nt && (uint64_t)s_teclas[s_it].ms * 1000u <= sim_us()) {
    s_it++;
  }
}

/* ---- plataforma.h (como en main.c) ---- */

uint32_t plat_ms(void)
{
  return HAL_GetTick();
}

void plat_led(bool encendido)
{
  s_led = encendido;
}

void plat_qspi_reiniciar(void)
{
  if (sim_qspi_ocupado()) {
    sim_qspi_abort_registro();   /* SET_BIT(QUADSPI->CR, QUADSPI_CR_ABORT) */
  }
  (void)HAL_QSPI_DeInit(&hqspi);
  sim_qspi_reset_rcc();          /* __HAL_RCC_QSPI_FORCE_RESET / RELEASE_RESET */
  mx_quadspi_init();
  s_reinicios++;
}
