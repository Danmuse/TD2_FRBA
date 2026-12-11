/*
 * stub_ajustes.h
 *
 * Stub de los ajustes del usuario (USER SETTINGS), cliente de interfaz.h:
 * registra BRIGHTNESS y BUZZER con funciones que solo los anotan por
 * USART2 y devuelven true:
 *   AJUSTE BRIGHTNESS = 70 %
 *   AJUSTE BUZZER = OFF
 * HOY NO ACTUAN: la placa no tiene hardware para regular el brillo (PA8,
 * LED_TFT_AUX, queda siempre encendido) ni buzzer. Al registrarse, la
 * interfaz los llama con los valores iniciales (BRIGHTNESS = 100 %,
 * BUZZER = ON). Cuando haya hardware, el modulo que lo maneje registra su
 * funcion en lugar de este stub (ver interfaz.h).
 */

#ifndef _STUB_AJUSTES_H_
#define _STUB_AJUSTES_H_

/* Registra los dos ajustes. Desde el bucle principal (app_iniciar). */
void stub_ajustes_iniciar(void);

#endif /* _STUB_AJUSTES_H_ */
