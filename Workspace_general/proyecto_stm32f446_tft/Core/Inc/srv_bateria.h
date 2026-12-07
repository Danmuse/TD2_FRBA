/*
 * srv_bateria.h
 *
 * Servicio de la bateria: nivel (0..4) y carga.
 *
 * Placa: CH_BT (PA7) en 1 = cargando. BT_25 (PC11), BT_50 (PC12), BT_75
 * (PD2) y BT_100 (PB4) forman un codigo termometro (todas con pull-down
 * interno). El nivel es la cantidad de lineas en 1 consecutivas desde
 * BT_25, cortando en el primer 0. Mientras carga, el indicador queda
 * desconectado y las cuatro lineas leen 0: en ese caso la interfaz
 * muestra solo el rayo.
 *
 * Con PRUEBAS_NUCLEO (la Nucleo no tiene esas lineas) se simula: cada
 * SRV_BAT_SIM_PASO_MS rota 4, 3, 2, 1, 0 barras y cargando.
 *
 * El filtro del nivel MOSTRADO (que no titile) esta en ui_bateria.
 */

#ifndef _SRV_BATERIA_H_
#define _SRV_BATERIA_H_

#include <stdbool.h>
#include <stdint.h>

#define SRV_BAT_NIVEL_MAX     4u
#define SRV_BAT_SIM_PASO_MS   5000u   /* solo con PRUEBAS_NUCLEO */

uint8_t srv_bat_nivel(void);
bool    srv_bat_cargando(void);

/* Decodificacion del codigo termometro (pura, para tests): bit0 = BT_25,
 * bit1 = BT_50, bit2 = BT_75, bit3 = BT_100 */
uint8_t srv_bat_decodificar(uint8_t lineas);

#endif /* _SRV_BATERIA_H_ */
