/*
 * ui_entrada.h
 *
 * Pulsador SW_ENC (PC13) -> eventos abstractos de la interfaz.
 *
 * Nucleo (ui_pulsador_*): funcion pura, sin HAL, testeable en host. Se le
 * pasa en cada llamada el nivel crudo (true = apretado) y el tiempo en ms.
 *  - Antirrebote por nivel: el nivel confirmado cambia cuando la muestra
 *    cruda se mantiene distinta UI_ANTIRREBOTE_MS.
 *  - Los tiempos de apretar y soltar son los del cambio crudo que despues
 *    se confirmo (el antirrebote no corre las duraciones).
 *  - Al soltar se clasifica: corta (< 2 s), larga (2-5 s), muy larga
 *    (>= 5 s).
 *  - Mientras sigue apretado se avisa una vez al cruzar 2 s y una vez al
 *    cruzar 5 s, solo si la muestra cruda sigue apretada: un aviso de
 *    umbral siempre termina en una pulsacion de esa categoria o mayor.
 *
 * Muestreo (ui_entrada_*): lee el pin desde el bucle principal (nunca
 * desde una ISR) con la polaridad de ui_config.h (activo en bajo con
 * PRUEBAS_NUCLEO, activo en alto en la placa).
 */

#ifndef _UI_ENTRADA_H_
#define _UI_ENTRADA_H_

#include <stdbool.h>
#include <stdint.h>

/* Eventos de un paso (mascara de bits) */
#define UI_PULS_APRETADO          0x01u   /* pulsacion confirmada       */
#define UI_PULS_UMBRAL_LARGO      0x02u   /* sigue apretado, cruzo 2 s  */
#define UI_PULS_UMBRAL_MUY_LARGO  0x04u   /* sigue apretado, cruzo 5 s  */
#define UI_PULS_CORTA             0x08u   /* solto antes de 2 s         */
#define UI_PULS_LARGA             0x10u   /* solto entre 2 y 5 s        */
#define UI_PULS_MUY_LARGA         0x20u   /* solto a los 5 s o despues  */

typedef struct {
  bool     estable;       /* nivel confirmado (true = apretado)          */
  bool     crudo;         /* ultima muestra cruda                        */
  uint32_t t_crudo;       /* ms del ultimo cambio de la muestra cruda    */
  uint32_t t_apretado;    /* ms en que empezo la pulsacion confirmada    */
  uint8_t  avisos;        /* umbrales ya avisados en esta pulsacion      */
} ui_pulsador_t;

/* Estado inicial: suelto (si arranca apretado, se confirma a los
 * UI_ANTIRREBOTE_MS como una pulsacion que empieza en 'ahora') */
void ui_pulsador_iniciar(ui_pulsador_t *p, bool apretado, uint32_t ahora);

/* Un paso con la muestra cruda; devuelve los eventos (UI_PULS_*) */
uint8_t ui_pulsador_paso(ui_pulsador_t *p, bool apretado, uint32_t ahora);

/* ms que lleva apretado (0 si esta suelto o con un soltar pendiente) */
uint32_t ui_pulsador_ms_apretado(const ui_pulsador_t *p, uint32_t ahora);

/* --- Muestreo del pin SW_ENC (con HAL) --- */
void     ui_entrada_iniciar(uint32_t ahora);
uint8_t  ui_entrada_muestrear(uint32_t ahora);
uint32_t ui_entrada_ms_apretado(uint32_t ahora);

#endif /* _UI_ENTRADA_H_ */
