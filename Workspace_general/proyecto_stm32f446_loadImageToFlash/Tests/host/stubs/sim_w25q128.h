/*
 * sim_w25q128.h
 *
 * Simulador de la W25Q128JV y del QUADSPI del STM32F446 para las pruebas en
 * la PC. sim_w25q128.c implementa las HAL_QSPI_* de stm32f4xx_hal.h (falso)
 * con la misma logica de estados que la HAL real, y detras una Flash de
 * 16 MB en RAM que se comporta como la de verdad:
 *  - borrar deja 0xFF; programar solo baja bits (AND); una pagina que cruza
 *    el limite de 256 bytes vuelve al principio de la pagina;
 *  - programar y borrar exigen WEL; mientras BUSY = 1 solo acepta leer los
 *    registros de estado y el reset (66h + 99h);
 *  - power-down (B9h/ABh), tRST y tRES1;
 *  - tiempo simulado: el bus a 45 MHz y los tiempos tipicos del datasheet.
 * Todo lo que no respeta el protocolo (comando con BUSY = 1, programar sin
 * WEL o sin borrar, cruzar una pagina, modos de linea o dummy equivocados)
 * se cuenta en sim_stats.errores: las pruebas exigen que quede en 0.
 *
 * Fallas que se pueden inyectar: ID distinto, Flash ausente, BUSY que no
 * baja nunca, bits que no se pueden programar, lectura dual corrupta,
 * timeout de una llamada a la HAL y corte de energia en la operacion N.
 */

#ifndef SIM_W25Q128_H
#define SIM_W25Q128_H

#include <setjmp.h>
#include <stdbool.h>
#include <stdint.h>

#define SIM_TAM  (16u * 1024u * 1024u)

typedef enum {
  SIM_OP_PROGRAMA,   /* 02h */
  SIM_OP_BORRADO,    /* 20h, 52h, D8h, C7h */
  SIM_OP_LECTURA     /* 03h, 0Bh, 3Bh */
} sim_op_t;

typedef enum {
  SIM_HAL_COMMAND,
  SIM_HAL_RECEIVE,
  SIM_HAL_TRANSMIT,
  SIM_HAL_AUTOPOLLING
} sim_hal_t;

typedef struct {
  uint32_t errores;              /* violaciones del protocolo (tiene que ser 0) */
  char     primer_error[160];
  uint32_t ignorados_colgada;    /* comandos ignorados por la falla de BUSY colgado */
  uint32_t programas;            /* paginas programadas */
  uint32_t borrados_4k, borrados_32k, borrados_64k, borrados_chip;
  uint32_t lecturas_03, lecturas_0b, lecturas_3b;
  uint32_t resets;               /* 66h + 99h aceptados */
  uint32_t comandos;             /* todo lo que llego a la Flash */
  uint32_t dir_mod_min, dir_mod_max;   /* rango tocado por programas y borrados */
  uint32_t ms_primera_mod;       /* cuando fue el primer programa o borrado */
  bool     hubo_mod;
} sim_stats_t;

extern sim_stats_t sim_stats;

/* Chip nuevo: todo en 0xFF, sin fallas, contadores y reloj en 0 */
void sim_reiniciar(void);
/* Corte y vuelta de la energia: la memoria queda, lo volatil se pierde
 * (WEL, BUSY, power-down) y el QUADSPI vuelve a su estado de reset */
void sim_reencender(void);

uint8_t *sim_memoria(void);
uint64_t sim_us(void);
void sim_avanzar_us(uint64_t us);

/* Fallas */
void sim_jedec(uint32_t id);                       /* por defecto 0xEF4018 */
void sim_ausente(bool ausente);                    /* sin Flash: todo lee 0xFF */
void sim_falla_busy_colgado(uint32_t n_op);        /* el programa/borrado n (desde 1) no termina nunca */
void sim_falla_bits_en_uno(uint32_t dir, uint8_t mascara);  /* esos bits no se pueden programar */
void sim_falla_dual(uint32_t ini, uint32_t fin, uint8_t xor_mascara); /* solo 3Bh lee mal en [ini, fin) */
void sim_falla_hal(sim_hal_t llamada, uint32_t n); /* la llamada n (desde 1) da timeout */
void sim_falla_lectura(uint8_t op, uint32_t dir);  /* el Receive de esa lectura da timeout (una vez) */
/* Corte de energia en la operacion n (desde 1) del tipo: un programa deja
 * grabada la primera mitad de los bytes, un borrado borra la primera mitad
 * de su zona y una lectura no llega a leer. Despues hace longjmp(*salto, 1). */
void sim_corte(sim_op_t tipo, uint32_t n, jmp_buf *salto);

/* Lo que hace plat_qspi_reiniciar() en la placa, por registro */
bool sim_qspi_ocupado(void);
void sim_qspi_abort_registro(void);
void sim_qspi_reset_rcc(void);

#endif /* SIM_W25Q128_H */
