/*
 * registro.h
 *
 * Registro de texto por USART2 (115200 8N1, inicializado en main.c; en la
 * Nucleo sale por el ST-LINK y en la placa por el CP2102N). Una linea con
 * formato printf, transmision bloqueante corta: llamar solo desde el bucle
 * principal, nunca desde una interrupcion.
 *
 * Lo usan los modulos de la interfaz para dejar constancia de lo que pasa
 * (imagenes de la W25Q128, operaciones de la API, clientes simulados).
 * Cada linea tiene que terminar en "\r\n" (la pone quien llama).
 */

#ifndef _REGISTRO_H_
#define _REGISTRO_H_

/* Largo maximo de una linea, sin el '\0': lo que sobra se corta */
#define REGISTRO_LINEA_MAX  120u

void registro(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#endif /* _REGISTRO_H_ */
