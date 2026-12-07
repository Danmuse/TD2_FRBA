/*
 * tft_app.h
 *
 * Integracion del display ILI9341 con el resto del firmware. Encapsula
 * todo lo del display para que main.c solo tenga tres lineas:
 *
 *    #include "tft_app.h"       // USER CODE BEGIN Includes
 *    tft_app_init();            // USER CODE BEGIN 2
 *    tft_app_tick();            // dentro del while (USER CODE BEGIN 3)
 *
 * Hardware (definido en el .ioc del grupo): SPI2 con DMA1 Stream4 para
 * TX; CS_TFT PB12, DC_TFT PC7, RST_TFT PC6. Portrait, sin touch.
 */

#ifndef _TFT_APP_H_
#define _TFT_APP_H_

#include <stdint.h>

/* Periodo de refresco de la pantalla, en ms (4 Hz) */
#define TFT_APP_PERIODO_MS  250u

/* Crea el driver sobre hspi2, inicializa el display (~1,3 s de resets y
 * esperas del driver) y dibuja la pantalla de prueba. Llamar una vez,
 * despues de MX_SPI2_Init() y MX_DMA_Init(). */
void tft_app_init(void);

/* Llamar en cada vuelta del bucle principal (nunca desde una ISR).
 * Refresca la pantalla cada TFT_APP_PERIODO_MS; el resto de las veces
 * vuelve enseguida. */
void tft_app_tick(void);

void tft_app_statistics(float temp, int32_t enc_pos);

#endif /* _TFT_APP_H_ */
