/*
 * loader_config.h
 *
 * TODA la configuracion del cargador esta en este archivo: se elige el modo
 * y las imagenes, se compila y se graba en el STM32. Ver README.md.
 *
 * EQUIVALENCIA CON LoadImageToFlash.ino (Blue Pill + W25Q64)
 *   NUM_IMAGE n                -> LOADER_IMG_<NOMBRE> 1 (la imagen n de la
 *                                 tabla de abajo). Se pueden grabar varias
 *                                 en la misma compilacion.
 *   WRITE_OR_READ == 0         -> LOADER_MODO LOADER_GRABAR (graba y ademas
 *                                 verifica)
 *   WRITE_OR_READ != 0         -> LOADER_MODO LOADER_VOLCAR con
 *                                 LOADER_VOLCAR_ID n (mismo formato de salida)
 *   QUARTER_IMAGE_SELECTED q   -> ya no hace falta: el F446RE tiene 512 KB
 *                                 y la imagen entra entera en el programa.
 *   HEADER_IMG (slot 63, q=2,  -> LOADER_IMG_HEADER, slot 6 (0x180000)
 *   0x7F0000)
 *   Direccion vieja NUM_IMAGE * 0x20000 -> nueva FMAP_SLOT_DIR(id) =
 *   id * 0x40000, con los datos desde +0x1000 (ver flash_map.h).
 *
 * Los #ifndef permiten cambiar cualquier valor con -D desde afuera (tests en
 * la PC); en CubeIDE basta con editar los valores de aca.
 */

#ifndef LOADER_CONFIG_H
#define LOADER_CONFIG_H

#include "flash_map.h"

/* ------------------------------------------------------------------ */
/* Modo                                                                */
/* ------------------------------------------------------------------ */
#define LOADER_GRABAR           1  /* graba y verifica las imagenes elegidas     */
#define LOADER_VERIFICAR        2  /* no escribe: lista los slots, chequea su
                                      CRC y compara las imagenes compiladas      */
#define LOADER_VOLCAR           3  /* vuelca el slot LOADER_VOLCAR_ID por la
                                      consola, como WRITE_OR_READ != 0           */
#define LOADER_BORRAR_IMAGENES  4  /* borra 0x000000-0x7FFFFF (bloques de 64 KB);
                                      exige LOADER_BORRAR_CONFIRMADO 1           */

#ifndef LOADER_MODO
#define LOADER_MODO  LOADER_VERIFICAR
#endif

/* ------------------------------------------------------------------ */
/* Imagenes de esta compilacion: 1 = se compila y se graba (o se       */
/* compara en VERIFICAR); 0 = no se enlaza.                            */
/* Las 10 suman 941640 bytes y la flash interna tiene 512 KB: van en   */
/* tres tandas (tres compilaciones).                                   */
/* ------------------------------------------------------------------ */
/* Tanda 1: 345600 bytes */
#ifndef LOADER_IMG_INSTR
#define LOADER_IMG_INSTR          0   /* id 0, 240x240 */
#endif
#ifndef LOADER_IMG_INDUC
#define LOADER_IMG_INDUC          0   /* id 1, 240x240 */
#endif
#ifndef LOADER_IMG_QMETER
#define LOADER_IMG_QMETER         0   /* id 2, 240x240 */
#endif
/* Tanda 2: 423240 bytes */
#ifndef LOADER_IMG_SIG
#define LOADER_IMG_SIG            1   /* id 3, 240x240 */
#endif
#ifndef LOADER_IMG_MBACK
#define LOADER_IMG_MBACK          1   /* id 4, 240x240 */
#endif
#ifndef LOADER_IMG_MFRAME_ENTIRE
#define LOADER_IMG_MFRAME_ENTIRE  1   /* id 5, 240x240 */
#endif
#ifndef LOADER_IMG_HEADER
#define LOADER_IMG_HEADER         1   /* id 6, 240x33 + 5 iconos de 28x15 */
#endif
#ifndef LOADER_IMG_MFRAME
#define LOADER_IMG_MFRAME         1   /* id 7, 240x120 */
#endif
/* Tanda 3: 230400 bytes */
#ifndef LOADER_IMG_SPLASH
#define LOADER_IMG_SPLASH         0   /* id 8, 240x240 */
#endif
#ifndef LOADER_IMG_USERSET
#define LOADER_IMG_USERSET        0   /* id 9, 240x240 */
#endif

/* ------------------------------------------------------------------ */
/* Opciones                                                            */
/* ------------------------------------------------------------------ */
/* Slot que vuelca LOADER_VOLCAR (0 a 31) */
#ifndef LOADER_VOLCAR_ID
#define LOADER_VOLCAR_ID  FMAP_ID_INSTR
#endif

/* 1 = antes de escribir o borrar espera ENTER o 's' por la consola. Hace
 * falta por el auto-reset: al abrir el puerto COM la placa arranca de nuevo.
 * 0 = arranca sin esperar (por ejemplo, sin consola). */
#ifndef LOADER_ESPERAR_CONFIRMACION
#define LOADER_ESPERAR_CONFIRMACION  1
#endif

/* Segunda confirmacion de LOADER_BORRAR_IMAGENES: poner 1 a proposito */
#ifndef LOADER_BORRAR_CONFIRMADO
#define LOADER_BORRAR_CONFIRMADO  0
#endif

/* Solo para diagnostico: prescaler del QUADSPI (180 MHz / (N + 1)). Sin
 * definir queda el del principal, 3 = 45 MHz. Por ejemplo 7 = 22,5 MHz si la
 * lectura dual falla por la senal (cables largos en una Nucleo). */
/* #define LOADER_QSPI_PRESCALER  7 */

/* Flash interna que se deja para el codigo del cargador (medido: ver
 * README.md). Las imagenes elegidas tienen que entrar en el resto. */
#define LOADER_RESERVA_CODIGO   (64u * 1024u)
#define LOADER_FLASH_INTERNA    (512u * 1024u)

/* ------------------------------------------------------------------ */
/* Chequeos en tiempo de compilacion                                   */
/* ------------------------------------------------------------------ */
#define LOADER_USA_IMAGENES  ((LOADER_MODO == LOADER_GRABAR) || (LOADER_MODO == LOADER_VERIFICAR))

#define LOADER_CANT_IMAGENES \
  (LOADER_IMG_INSTR + LOADER_IMG_INDUC + LOADER_IMG_QMETER + LOADER_IMG_SIG + \
   LOADER_IMG_MBACK + LOADER_IMG_MFRAME_ENTIRE + LOADER_IMG_HEADER + LOADER_IMG_MFRAME + \
   LOADER_IMG_SPLASH + LOADER_IMG_USERSET)

#define LOADER_BYTES_IMAGENES \
  (LOADER_IMG_INSTR * FMAP_LARGO_240X240 + LOADER_IMG_INDUC * FMAP_LARGO_240X240 + \
   LOADER_IMG_QMETER * FMAP_LARGO_240X240 + LOADER_IMG_SIG * FMAP_LARGO_240X240 + \
   LOADER_IMG_MBACK * FMAP_LARGO_240X240 + LOADER_IMG_MFRAME_ENTIRE * FMAP_LARGO_240X240 + \
   LOADER_IMG_HEADER * FMAP_LARGO_HEADER + LOADER_IMG_MFRAME * FMAP_LARGO_MFRAME + \
   LOADER_IMG_SPLASH * FMAP_LARGO_240X240 + LOADER_IMG_USERSET * FMAP_LARGO_240X240)

#if (LOADER_MODO < LOADER_GRABAR) || (LOADER_MODO > LOADER_BORRAR_IMAGENES)
#error "loader_config.h: LOADER_MODO tiene que ser LOADER_GRABAR, LOADER_VERIFICAR, LOADER_VOLCAR o LOADER_BORRAR_IMAGENES"
#endif

#if (LOADER_MODO == LOADER_GRABAR) && (LOADER_CANT_IMAGENES == 0)
#error "loader_config.h: LOADER_GRABAR sin imagenes. Pone en 1 alguna LOADER_IMG_..."
#endif

#if LOADER_USA_IMAGENES && (LOADER_BYTES_IMAGENES > (LOADER_FLASH_INTERNA - LOADER_RESERVA_CODIGO))
#error "loader_config.h: las imagenes elegidas no entran en la flash interna del STM32 (512 KB menos 64 KB para el codigo = 458752 bytes). Pone en 0 alguna LOADER_IMG_... y grabala en otra compilacion (ver las tandas)."
#endif

#if (LOADER_MODO == LOADER_BORRAR_IMAGENES) && (LOADER_BORRAR_CONFIRMADO != 1)
#error "loader_config.h: LOADER_BORRAR_IMAGENES borra TODAS las imagenes (0x000000-0x7FFFFF). Para confirmarlo pone tambien LOADER_BORRAR_CONFIRMADO 1."
#endif

#if (LOADER_MODO == LOADER_VOLCAR) && ((LOADER_VOLCAR_ID < 0) || (LOADER_VOLCAR_ID >= FMAP_SLOT_CANT))
#error "loader_config.h: LOADER_VOLCAR_ID tiene que estar entre 0 y 31"
#endif

#endif /* LOADER_CONFIG_H */
