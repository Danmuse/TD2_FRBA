/*
 * srv_bateria.h
 *
 * Servicio de la bateria: lineas del indicador, nivel (0..4) y carga.
 * Es un objeto activo y un cliente de la interfaz (interfaz.h): al
 * arrancar y despues cada SRV_BAT_PERIODO_MS lee las lineas y llama a
 * interfaz_bateria(nivel, cargando).
 *
 * Placa (esquematico Rev 2.1): las lineas llegan por optoacopladores
 * TLP291 (U14 para CH_BT, U15 para BT_25..BT_100), activas en alto, con
 * el pull-down interno del MCU (R24..R32 no estan montadas).
 *  - CH_BT (PA7) es la red +9V: en 1, adaptador conectado; la interfaz lo
 *    muestra como "cargando" (solo el rayo).
 *  - BT_25 (PC11), BT_50 (PC12), BT_75 (PD2) y BT_100 (PB4) forman un
 *    codigo termometro: el nivel es la cantidad de lineas en 1
 *    consecutivas desde BT_25, cortando en el primer 0.
 *  - SRV_BAT_CRUZAR_BT50_BT75 = 1 intercambia BT_50 y BT_75 antes de
 *    decodificar (en la placa el indicador salta de 1 a 3 barras: se
 *    sospecha que estan cruzadas). Apagada por defecto; el registro
 *    muestra siempre las lineas como se leen de los pines.
 *  - Los comparadores del indicador (LM324, U6) se alimentan de +BATT por
 *    Q2, con el gate en +9V: con el adaptador conectado quedan sin
 *    alimentacion y las cuatro BT_xx leen 0.
 *
 * Registro por USART2 (115200; en la placa sale por el CP2102N, en la
 * Nucleo por el ST-LINK): la primera lectura despues de srv_bat_iniciar y
 * cada cambio de las lineas, con las lineas crudas y el nivel decodificado:
 *   BAT inicio t=120 ms: CH_BT=0 BT_25=1 BT_50=1 BT_75=1 BT_100=0 -> nivel 3
 *   (con el cruce activo, al final: ", BT_50/BT_75 cruzadas")
 *   BAT cambio t=95250 ms: CH_BT=1 BT_25=0 BT_50=0 BT_75=0 BT_100=0 -> nivel 0, cargando
 *
 * Con PRUEBAS_NUCLEO (la Nucleo no tiene esas lineas) se simulan las
 * lineas: cada SRV_BAT_SIM_PASO_MS rota 4, 3, 2, 1, 0 barras y cargando
 * (solo CH_BT en 1), y se registran igual.
 *
 * El filtro del nivel MOSTRADO (que no titile) esta en ui_bateria.
 */

#ifndef _SRV_BATERIA_H_
#define _SRV_BATERIA_H_

#include <stdbool.h>
#include <stdint.h>

#define SRV_BAT_NIVEL_MAX     4u
#define SRV_BAT_PERIODO_MS    250u    /* lectura y aviso a la interfaz  */
#define SRV_BAT_SIM_PASO_MS   5000u   /* solo con PRUEBAS_NUCLEO */

/* 1: intercambia BT_50 y BT_75 antes de decodificar (ver arriba) */
#ifndef SRV_BAT_CRUZAR_BT50_BT75
#define SRV_BAT_CRUZAR_BT50_BT75  0
#endif

/* Lineas crudas: bit0 = BT_25, bit1 = BT_50, bit2 = BT_75, bit3 = BT_100,
 * bit4 = CH_BT */
#define SRV_BAT_LINEAS_NIVEL  0x0Fu
#define SRV_BAT_LINEA_CH_BT   0x10u

typedef struct {
  uint8_t lineas;     /* crudas, como arriba                          */
  uint8_t nivel;      /* srv_bat_decodificar(lineas)                  */
  bool    cargando;   /* CH_BT en 1                                   */
} srv_bat_lectura_t;

/* Arranca el objeto activo: lee, registra y avisa a la interfaz enseguida
 * y despues cada SRV_BAT_PERIODO_MS (despues de ui_maquina_iniciar). La
 * primera lectura se registra aunque las lineas no cambien. */
void srv_bat_iniciar(void);

/* Despacha sus eventos (app_tick, despues de cada TimeEvent_run_iteration) */
void srv_bat_despachar(void);

/* Lee las lineas una vez, decodifica y registra si corresponde */
void srv_bat_leer(srv_bat_lectura_t *l);

/* Lineas crudas, sin registrar */
uint8_t srv_bat_lineas(void);

/* Decodificacion del codigo termometro (pura, para tests): usa los bits
 * de BT_25..BT_100 */
uint8_t srv_bat_decodificar(uint8_t lineas);

/* Las lineas que se decodifican: con SRV_BAT_CRUZAR_BT50_BT75, BT_50 y
 * BT_75 intercambiadas; si no, igual (pura, para tests) */
uint8_t srv_bat_corregir(uint8_t lineas);

#endif /* _SRV_BATERIA_H_ */
