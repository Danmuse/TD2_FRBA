#ifndef INC_ADC_DAC_H_
#define INC_ADC_DAC_H_

#include <stdint.h>
#include "stm32f4xx_hal.h"

// Modos de trabajo para Variante A
typedef enum {
    MODO_DIRECTO = 0, // Entrega al DAC el código ADC crudo
    MODO_INVERTIDO,   // Entrega al DAC (4095 - código ADC)
    MODO_FILTRADO,    // Entrega al DAC el resultado del filtro IIR
    CANT_MODOS
} modo_trabajo_t;

// Estados del servicio ADC sin bloqueo
typedef enum {
    ADC_ESTADO_REPOSO = 0,
    ADC_ESTADO_CONVIRTIENDO
} adc_estado_t;

// Estructura de comunicación compartida entre tareas
typedef struct {
    uint32_t num_muestra;      // Contador secuencial de muestras
    uint16_t codigo_adc;       // Lectura cruda del ADC (0..4095)
    float    resultado_filtro; // Salida del filtro IIR en float 32 bits
    uint16_t codigo_dac;       // Código aplicado/demandado al DAC
    modo_trabajo_t modo;       // Modo de trabajo actual
    uint32_t instante_inicio;  // Instante de inicio de la conversión (ticks/DWT)
    uint8_t  dato_nuevo;       // Flag de disponibilidad para Procesamiento
} datos_compartidos_t;

// Prototipos de tareas
void tarea_botones(void *p);
void tarea_inicio_adc(void *p);
void tarea_procesamiento(void *p);
void tarea_dac(void *p);
void tarea_telemetria(void *p);
void tarea_servicio_serie(void *p);
void tarea_led_indicador(void *p);

#endif /* INC_ADC_DAC_H_ */
