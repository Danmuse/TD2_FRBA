/*
 * consola.h
 *
 * Consola del cargador: USART2 a 115200 8N1 (PA2/PA3, al CP2102N de la placa
 * o al ST-LINK de una Nucleo). La salida va por printf (consola.c redirige
 * __io_putchar a la UART y deja stdout sin buffer).
 *
 * En la PC (Tests/host) estas funciones las da un stub que guarda la salida y
 * simula las teclas.
 */

#ifndef CONSOLA_H
#define CONSOLA_H

#include <stddef.h>
#include <stdint.h>

void con_iniciar(void);

/* printf a la consola */
void con_printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* n bytes tal cual (el volcado) */
void con_escribir(const char *s, size_t n);

/* Una tecla, o -1 si no llego ninguna en timeout_ms */
int con_leer_tecla(uint32_t timeout_ms);

/* Descarta lo que haya llegado por la UART (basura al abrir el puerto) */
void con_descartar_entrada(void);

#endif /* CONSOLA_H */
