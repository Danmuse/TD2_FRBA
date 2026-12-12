/*
 * stub_generador.h
 *
 * Generador de senales SIMULADO: cliente de interfaz.h que solo registra
 * por USART2 lo que le pide la interfaz; las tres operaciones devuelven
 * true. El modulo real del generador (AD9833, MCP4725, ...) lo reemplaza
 * registrando las mismas operaciones (interfaz_registrar_generador).
 *
 *   GEN aplicar: SINE 1000 Hz 1000 mVpp 0 mV
 *   GEN encender: SQUARE 2000 Hz 1500 mVpp -200 mV
 *   GEN apagar
 */

#ifndef _STUB_GENERADOR_H_
#define _STUB_GENERADOR_H_

/* Registra las operaciones en la interfaz (despues de ui_maquina_iniciar) */
void stub_generador_iniciar(void);

#endif /* _STUB_GENERADOR_H_ */
