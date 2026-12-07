/*
 * tft_app.h
 *
 * Integracion del display ILI9341 y de la interfaz con el resto del
 * firmware. main.c solo tiene:
 *
 *    #include "tft_app.h"       // via main.h (USER CODE BEGIN Includes)
 *    tft_app_init();            // USER CODE BEGIN 2
 *    tft_app_tick();            // dentro del while (USER CODE BEGIN 3)
 *
 * Hardware (definido en el .ioc del grupo): SPI2 con DMA1 Stream4 para
 * TX; CS_TFT PB12, DC_TFT PC7, RST_TFT PC6. Portrait, sin touch.
 *
 * Con UI_PANTALLA_DIAGNOSTICO = 1 (ui_config.h) se muestra la pantalla de
 * diagnostico de Danmuse (temperatura y encoder) en lugar de la interfaz,
 * y main.c la refresca con tft_app_statistics().
 */

#ifndef _TFT_APP_H_
#define _TFT_APP_H_

#include <stdint.h>

#include "ui_config.h"

/* Crea el driver sobre hspi2, inicializa el display (~1,3 s de resets y
 * esperas del driver) y arranca la interfaz (dibuja el splash). Llamar
 * una vez, despues de MX_SPI2_Init() y MX_DMA_Init(). */
void tft_app_init(void);

/* Llamar en cada vuelta del bucle principal (nunca desde una ISR): tick
 * de la interfaz (TimeEvent por ms, pulsador y despacho de eventos). */
void tft_app_tick(void);

#if UI_PANTALLA_DIAGNOSTICO
void tft_app_statistics(float temp, int32_t enc_pos);
#endif

#endif /* _TFT_APP_H_ */
