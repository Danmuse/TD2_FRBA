/*
 * adc_dual.h
 *
 * ADC1 + ADC2 en modo dual interleaved sobre PA5 (ADC_CHANNEL_5).
 * Trigger: TIM2 TRGO (750 kHz) -> 2 muestras por trigger -> fs = 1.5 MSPS.
 * DMA2 Stream0 circular, palabras de 32 bits (ADC1 en [15:0], ADC2 en [31:16]).
 *
 * Fuera del modo dual, ADC1 queda en su config base de CubeMX (PA4, polling).
 */

#ifndef ADC_DUAL_H
#define ADC_DUAL_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32f4xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

/* Tamaño del buffer circular en palabras de 32 bits (2 muestras por palabra).
 * 8192 palabras = 32 KB -> cada mitad = 8192 muestras = 5.46 ms a 1.5 MSPS. */
#ifndef ADC_DUAL_BUF_WORDS
#define ADC_DUAL_BUF_WORDS   8192u
#endif
#define ADC_DUAL_HALF_WORDS  (ADC_DUAL_BUF_WORDS / 2u)

/* Frecuencia de muestreo total (par ADC1+ADC2): 2 * 750 kHz.
 * Debe coincidir con TIM2: 90 MHz / (PSC+1) / (ARR+1) = 750 kHz. */
#define ADC_DUAL_FS_HZ       (1500000.0)

/* Entra en modo dual y arranca la captura continua. false si algo falla. */
bool     adc_dual_enter(void);

/* Para la captura y devuelve ADC1 a su config base (PA4, polling). */
void     adc_dual_exit(void);

bool     adc_dual_is_active(void);

/* Si hay una mitad lista, devuelve true y deja en *words el puntero a sus
 * ADC_DUAL_HALF_WORDS palabras. Hay que llamar adc_dual_release() al terminar
 * y antes de que se llene la otra mitad (~5.46 ms), o se cuenta un overrun. */
bool     adc_dual_acquire(const uint32_t **words);
void     adc_dual_release(void);

/* Cantidad de mitades perdidas/pisadas desde adc_dual_enter(). */
uint32_t adc_dual_overruns(void);

#ifdef __cplusplus
}
#endif

#endif /* ADC_DUAL_H */
