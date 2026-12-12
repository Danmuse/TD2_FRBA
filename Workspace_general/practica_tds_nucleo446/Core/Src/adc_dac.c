/*
 * adc_dac.c
 *
 *  Created on: Oct 23, 2026
 *      Author: ddimodica
 */

#include "adc_dac.h"
#include "arrebote.h"
#include "main.h"
#include "dwt.h"
#include <stdio.h>

extern ADC_HandleTypeDef hadc1;
extern DAC_HandleTypeDef hdac;
extern UART_HandleTypeDef huart2;

// Instancia compartida global (acceso atómico por ejecutivo cooperativo mono-hilo)
static datos_compartidos_t datos_sistema = {
    .num_muestra = 0,
    .codigo_adc = 0,
    .resultado_filtro = 0.0f,
    .codigo_dac = 0,
    .modo = MODO_DIRECTO,
    .instante_inicio = 0,
    .dato_nuevo = 0
};

static arrebote pulsador_b1;

// Buffer de telemetría y control de transmisión por UART
static char buffer_telemetria[64];
static uint8_t idx_tx = 0;
static uint8_t len_tx = 0;
static uint8_t trama_lista = 0;

// Estructura de comunicación compartida
extern datos_compartidos_t datos_sistema;

// Inicialización de periféricos y estructuras
void adc_dac_inicializar(void) {
    inicializar_arrebote(&pulsador_b1, 1, 20); // Activo en cero, 20 ticks de antirrebote
    HAL_DAC_Start(&hdac, DAC_CHANNEL_1);
}

/* --------------------------------------------------------------------------
 * Tarea 1: Botones (P=1, Off=0)
 * -------------------------------------------------------------------------- */
void tarea_botones(void *p) {
	// Demora sándwich que fuerza un tiempo de ~2000 us
	// for (volatile uint32_t i = 0; i < 20000; i++);

	chequear_arrebote(&pulsador_b1, HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin));
    if (hay_flanco_arrebote(&pulsador_b1)) {
        // Variante A: Alterna entre DIRECTO, INVERTIDO y FILTRADO
        datos_sistema.modo = (datos_sistema.modo + 1) % CANT_MODOS;
    }
}

/* --------------------------------------------------------------------------
 * Tarea 2: Inicio ADC - Servicio de 2 estados no bloqueante (P=2, Off=0)
 * -------------------------------------------------------------------------- */
void tarea_inicio_adc(void *p) {
    static adc_estado_t estado_adc = ADC_ESTADO_REPOSO;
    static uint8_t contador_llamadas = 0;

    // Demora sándwich que fuerza un tiempo de ~2000 us
    // for (volatile uint32_t i = 0; i < 20000; i++);

    switch (estado_adc) {
        case ADC_ESTADO_REPOSO:
            // Dispara conversión en la 1.ª activación y luego cada 5 activaciones (10 ms)
            if (contador_llamadas == 0) {
                HAL_ADC_Start(&hadc1);
                datos_sistema.instante_inicio = dwt_read();
                estado_adc = ADC_ESTADO_CONVIRTIENDO;
            }
            contador_llamadas = (contador_llamadas + 1) % 5;
            break;

        case ADC_ESTADO_CONVIRTIENDO:
            // Consulta de End of Conversion sin esperar (no bloqueante)
            if (__HAL_ADC_GET_FLAG(&hadc1, ADC_FLAG_EOC)) {
                datos_sistema.codigo_adc = (uint16_t)HAL_ADC_GetValue(&hadc1);
                datos_sistema.num_muestra++;
                datos_sistema.dato_nuevo = 1; // Notifica disponibilidad a Procesamiento
                estado_adc = ADC_ESTADO_REPOSO;
            }
            break;
    }
}

/* --------------------------------------------------------------------------
 * Tarea 3: Procesamiento - Filtro IIR y lógica de modo (P=2, Off=1)
 * -------------------------------------------------------------------------- */
void tarea_procesamiento(void *p) {
    static uint8_t primera_muestra = 1;
    float x_k = (float)datos_sistema.codigo_adc;

    // Demora sándwich que fuerza un tiempo de ~2000 us
    // for (volatile uint32_t i = 0; i < 20000; i++);

    if (datos_sistema.dato_nuevo) {
        // Filtro IIR: y[k] = y[k-1] + (x[k] - y[k-1]) / 8
        if (primera_muestra) {
            datos_sistema.resultado_filtro = x_k; // Carga inicial para evitar transitorios
            primera_muestra = 0;
        } else {
            datos_sistema.resultado_filtro += (x_k - datos_sistema.resultado_filtro) / 8.0f;
        }

        // Selección de salida según el modo activo
        float salida = 0.0f;
        switch (datos_sistema.modo) {
            case MODO_DIRECTO:
                salida = x_k;
                break;
            case MODO_INVERTIDO:
                salida = 4095.0f - x_k;
                break;
            case MODO_FILTRADO:
                salida = datos_sistema.resultado_filtro;
                break;
            default:
                salida = x_k;
                break;
        }

        // Saturación en el intervalo [0, 4095]
        if (salida < 0.0f) salida = 0.0f;
        if (salida > 4095.0f) salida = 4095.0f;

        datos_sistema.codigo_dac = (uint16_t)salida;
        datos_sistema.dato_nuevo = 0; // Consume el dato cargado
    }
}

/* --------------------------------------------------------------------------
 * Tarea 4: DAC (P=2, Off=1)
 * -------------------------------------------------------------------------- */
void tarea_dac(void *p) {
	// Demora sándwich que fuerza un tiempo de ~2000 us
	for (volatile uint32_t i = 0; i < 20000; i++);

	HAL_DAC_SetValue(&hdac, DAC_CHANNEL_1, DAC_ALIGN_12B_R, datos_sistema.codigo_dac);
}

/* --------------------------------------------------------------------------
 * Tarea 5: Telemetría - Captura de instantánea cada 200 ms (P=4, Off=2)
 * -------------------------------------------------------------------------- */
void tarea_telemetria(void *p) {
    static uint8_t contador_200ms = 0;
    /*
    if (!trama_lista) {
        if (++contador_200ms >= 50) { // 50 * 4 ms = 200 ms
            contador_200ms = 0;
            len_tx = (uint8_t)snprintf(buffer_telemetria, sizeof(buffer_telemetria),
                "N=%lu X=%u Y=%u U=%u M=%u\r\n",
                datos_sistema.num_muestra,
                datos_sistema.codigo_adc,
                (uint16_t)datos_sistema.resultado_filtro,
                datos_sistema.codigo_dac,
                (unsigned int)datos_sistema.modo);
            idx_tx = 0;
            trama_lista = 1;
        }
    }
    */

    // Demora sándwich que fuerza un tiempo de ~2000 us
    // for (volatile uint32_t i = 0; i < 20000; i++);

    // El contador de tiempo (4 ms por llamada) debe avanzar SIEMPRE
	if (++contador_200ms >= 50) { // 50 llamadas * 4 ms = 200 ms
		contador_200ms = 0; // Reinicia el período de 200 ms
		// Solo toma la instantánea y arma la nueva trama si la anterior ya terminó de enviarse
		if (!trama_lista) {
			len_tx = (uint8_t)snprintf(buffer_telemetria, sizeof(buffer_telemetria),
				"N=%lu X=%u Y=%u U=%u M=%u\r\n",
				datos_sistema.num_muestra,
				datos_sistema.codigo_adc,
				(uint16_t)datos_sistema.resultado_filtro,
				datos_sistema.codigo_dac,
				(unsigned int)datos_sistema.modo);
			idx_tx = 0;
			trama_lista = 1;
		}
	}
}

/* --------------------------------------------------------------------------
 * Tarea 6: Servicio Serie - Transmisión por bytes con TXE/TC (P=1, Off=0)
 * -------------------------------------------------------------------------- */
void tarea_servicio_serie(void *p) {
	// Demora sándwich que fuerza un tiempo de ~2000 us
	// for (volatile uint32_t i = 0; i < 20000; i++);

	if (trama_lista) {
        if (idx_tx < len_tx) {
            // Reutilización de TXE para enviar un byte por llamada
            if (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_TXE) == SET) {
                huart2.Instance->DR = (uint8_t)buffer_telemetria[idx_tx++];
            }
        } else {
            // Verificación del flag TC para liberar el búfer tras transmitir el último bit
            if (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_TC) == SET) {
                trama_lista = 0;
            }
        }
    }
}

/* --------------------------------------------------------------------------
 * Tarea 7: Led de actividad (P=1, Off=0)
 * -------------------------------------------------------------------------- */
void tarea_led_indicador(void *p) {
    static uint16_t ticks_led = 500; // Parpadeo a ~1 Hz (cambia cada 500 ms)

    // Demora sándwich que fuerza un tiempo de ~2000 us
    // for (volatile uint32_t i = 0; i < 20000; i++);

    if (!(--ticks_led)) {
        ticks_led = 500;
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
    }
}




















