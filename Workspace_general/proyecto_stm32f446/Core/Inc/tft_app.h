/*
 * tft_app.h
 *
 * Integracion del display ILI9341 con el resto del firmware: crea el
 * driver. La interfaz la arranca app.c (app_iniciar), que llama a
 * tft_app_init y le pasa el LCD (tft_app_lcd) a la interfaz.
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

#include "ili9341.h"
#include "ui_config.h"

/* Crea el driver sobre hspi2 e inicializa el display (~1,3 s de resets y
 * esperas del driver); con UI_PANTALLA_DIAGNOSTICO, tambien la pantalla
 * de diagnostico. Una vez, despues de MX_SPI2_Init() y MX_DMA_Init() (lo
 * llama app_iniciar). */
void tft_app_init(void);

/* El LCD creado por tft_app_init (NULL si no se pudo crear) */
ili9341_t *tft_app_lcd(void);

#if UI_PANTALLA_DIAGNOSTICO
void tft_app_statistics(float temp, int32_t enc_pos);
#endif

#endif /* _TFT_APP_H_ */
