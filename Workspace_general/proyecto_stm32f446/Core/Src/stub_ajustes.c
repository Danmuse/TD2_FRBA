/*
 * stub_ajustes.c
 *
 * Stub de los ajustes del usuario (ver stub_ajustes.h). Solo usa
 * interfaz.h y el registro por USART2.
 */

#include "stub_ajustes.h"

#include <stdbool.h>
#include <stdint.h>

#include "interfaz.h"
#include "registro.h"

/* PA8 (LED_TFT_AUX) queda como esta: encendido */
static bool aplicar_brillo(int32_t porciento)
{
  registro("AJUSTE BRIGHTNESS = %ld %%\r\n", (long)porciento);
  return true;
}

/* No hay buzzer */
static bool aplicar_buzzer(int32_t encendido)
{
  registro("AJUSTE BUZZER = %s\r\n", (0 != encendido) ? "ON" : "OFF");
  return true;
}

void stub_ajustes_iniciar(void)
{
  (void)interfaz_registrar_ajuste(INTERFAZ_AJUSTE_BRILLO, aplicar_brillo);
  (void)interfaz_registrar_ajuste(INTERFAZ_AJUSTE_BUZZER, aplicar_buzzer);
}
