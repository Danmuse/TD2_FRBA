/*
 * srv_generador.h
 *
 * Servicio del generador de senales. La interfaz (pantalla del generador)
 * solo usa estas funciones; hoy las implementa un stub que registra cada
 * llamada por USART2 (srv_generador_stub.c). Cuando esten los drivers se
 * reemplaza la implementacion sin tocar pantallas ni maquina de estados.
 *
 * Hardware (para la implementacion real):
 *  AD9833 (reloj de 25 MHz) -> filtro -> MPY634 como divisor:
 *      Vout = 10 * (DDS_IN - DAC1) / (2 * DAC0)
 *  DAC0 (MCP4725, I2C 0x60) fija la amplitud en forma inversa y DAC1
 *  (MCP4725, 0x61) el offset; estan acoplados y dependen de la forma de
 *  onda. La salida va por dos caminos: al THS3095 y al BNC (alimentado
 *  por EN_OPAMP, PB1) y al OPA564 hacia la medicion (EN_AMP, PB10).
 *
 * SECUENCIA SEGURA que tiene que respetar la implementacion real:
 *  - NUNCA DAC0 = 0 con alguna etapa alimentada (EN_OPAMP o EN_AMP): la
 *    salida se va al riel.
 *  - Encender: 1) DAC0 y DAC1 con los valores de la configuracion (DAC0
 *    distinto de 0); 2) AD9833: forma y frecuencia, salir de sleep;
 *    3) EN_OPAMP en alto.
 *  - Apagar, al reves: 1) EN_OPAMP en bajo; 2) AD9833 a sleep; 3) DACs a
 *    un valor seguro (DAC0 sigue distinto de 0 mientras EN_AMP este en
 *    alto).
 *  - Aplicar con el generador encendido (los cambios son en vivo): el
 *    orden de escritura de los DACs no puede pasar por DAC0 = 0.
 */

#ifndef _SRV_GENERADOR_H_
#define _SRV_GENERADOR_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum {
  SRV_GEN_SENO = 0,
  SRV_GEN_CUADRADA,
  SRV_GEN_TRIANGULAR,
  SRV_GEN_FORMAS
} srv_gen_forma_t;

typedef struct {
  srv_gen_forma_t forma;
  uint32_t frecuencia_hz;
  uint8_t  exponente;       /* multiplicador x10^exponente: paso de la
                               frecuencia en la interfaz (0..5)          */
  uint16_t amplitud_mvpp;
  int16_t  offset_mv;
} srv_gen_config_t;

/* Estado inicial: apagado */
void srv_gen_iniciar(void);

/* Aplica la configuracion (tambien con el generador encendido) */
void srv_gen_aplicar(const srv_gen_config_t *cfg);

void srv_gen_encender(void);
void srv_gen_apagar(void);
bool srv_gen_encendido(void);

/* Nombre de la forma para la interfaz y el registro: "SINE", "SQUARE",
 * "TRIANGLE" */
const char *srv_gen_nombre_forma(srv_gen_forma_t forma);

#endif /* _SRV_GENERADOR_H_ */
