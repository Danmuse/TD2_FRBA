/*
 * ui_config.h
 *
 * Configuracion de la interfaz: maquina (placa o Nucleo), entradas,
 * tiempos y pasos. Lo marcado PROVISORIO se va a redefinir cuando esten
 * los drivers reales.
 */

#ifndef _UI_CONFIG_H_
#define _UI_CONFIG_H_

#include "interfaz.h"   /* rangos del generador */

/* Ajustes de ESTA maquina, si existe el archivo (no se versiona):
 * PRUEBAS_NUCLEO = se prueba en la NUCLEO-F446RE en vez de la placa */
#if defined(__has_include)
#  if __has_include("config_local.h")
#    include "config_local.h"
#  endif
#endif

/* Pantalla de diagnostico de Danmuse (temperatura y posicion del
 * encoder) EN LUGAR de la interfaz. Desactivada por defecto. Para
 * activarla: definirla en 1 (config_local.h o -DUI_PANTALLA_DIAGNOSTICO=1) */
#ifndef UI_PANTALLA_DIAGNOSTICO
#define UI_PANTALLA_DIAGNOSTICO  0
#endif

/* USER SETTINGS en el menu (la cuarta opcion). Activado por defecto. Para
 * sacarlo sin tocar codigo: definirlo en 0 (config_local.h o
 * -DUI_MENU_AJUSTES=0). Los ajustes siguen existiendo, con sus valores
 * iniciales (interfaz.h). */
#ifndef UI_MENU_AJUSTES
#define UI_MENU_AJUSTES  1
#endif

/* ------------------------------------------------------------------ */
/* Entradas (ui_entrada, muestreo de 1 ms)                             */
/* ------------------------------------------------------------------ */
/* Encoder: el giro sale de la diferencia de g_encoder.position entre dos
 * muestras (el driver no se toca). En 82e30c3 Danmuse invirtio el signo
 * de step() despues de probarlo en la placa: se toma que el giro horario
 * SUMA posicion (el comentario "up = horario" del driver es de antes), y
 * por defecto una diferencia positiva es GIRO horario. Si en la placa
 * queda al reves, poner 1. PROVISORIO hasta probarlo (checklist). */
#ifndef UI_ENCODER_INVERTIR
#define UI_ENCODER_INVERTIR           0
#endif
/* Cuentas del driver por cada detente (el driver cuenta en el flanco de
 * subida de CLK). PROVISORIO hasta probarlo en la placa (checklist). */
#ifndef UI_ENCODER_PASOS_POR_DETENTE
#define UI_ENCODER_PASOS_POR_DETENTE  1
#endif

/* Pulsador SW_ENC (PC13). En la placa cierra a 3V3 (activo en alto, R56 a
 * GND): PULSAR al apretar. En la Nucleo es el pulsador B1, activo en bajo,
 * y hace de encoder: corta (se suelta antes de UI_B1_LARGA_MS) = giro
 * horario; al llegar a UI_B1_LARGA_MS apretado = PULSAR. */
#ifdef PRUEBAS_NUCLEO
#define UI_PULSADOR_ACTIVO_BAJO    1
#define UI_PULSADOR_B1             1
#else
#define UI_PULSADOR_ACTIVO_BAJO    0
#define UI_PULSADOR_B1             0
#endif
#define UI_ANTIRREBOTE_MS          25u    /* nivel estable (20-30 ms)          */
#define UI_B1_LARGA_MS             1000u

/* Terminal por USART2: 'a' = giro antihorario, 'd' = giro horario,
 * Enter = PULSAR. Prendida en la Nucleo; en la placa, apagada por
 * defecto (ponerla en 1 en config_local.h o con -DUI_TERMINAL=1). */
#ifndef UI_TERMINAL
#  ifdef PRUEBAS_NUCLEO
#    define UI_TERMINAL  1
#  else
#    define UI_TERMINAL  0
#  endif
#endif

/* ------------------------------------------------------------------ */
/* Tiempos (TimeEvent, en ms)                                          */
/* ------------------------------------------------------------------ */
#define UI_MUESTREO_MS             1u
#define UI_SPLASH_MS               1000u
#define UI_ILUSTRACION_MS          1000u
#define UI_PARPADEO_VISIBLE_MS     850u   /* como el prototipo                 */
#define UI_PARPADEO_OCULTO_MS      230u
#define UI_ENC_BATERIA_MS          3000u  /* encabezado: bateria 3 s ...       */
#define UI_ENC_TEMPERATURA_MS      1000u  /* ... y temperatura 1 s             */
#define UI_BATERIA_FILTRO_MS       2000u  /* el nivel mostrado cambia si el
                                             nuevo se mantiene este tiempo     */
#define UI_BATERIA_FIN_CARGA_MS    2000u  /* al terminar la carga, espera
                                             maxima a que el nivel se repita   */

/* Cola de eventos de la interfaz. Se despacha despues de cada ms: el
 * muestreo, los TimeEvent, las entradas y a lo sumo un evento por tipo de
 * dato. Las entradas no pueden ocupar los ultimos UI_COLA_RESERVA lugares:
 * quedan para los TimeEvent (5) y los datos (5 tipos), con margen. */
#define UI_COLA_EVENTOS            32u
#define UI_COLA_RESERVA            12u

/* ------------------------------------------------------------------ */
/* Generador: pasos de edicion y valores iniciales                     */
/* ------------------------------------------------------------------ */
#define UI_GEN_AMPLITUD_PASO_MVPP  100u    /* PROVISORIO: 0,1 V        */
#define UI_GEN_OFFSET_PASO_MV      100     /* PROVISORIO: 0,1 V        */
#define UI_GEN_EXPONENTE_MAX       5u      /* MULTIPLIER x10^0..x10^5  */

#define UI_GEN_INICIAL_FRECUENCIA_HZ  1000u
#define UI_GEN_INICIAL_EXPONENTE      3u
#define UI_GEN_INICIAL_AMPLITUD_MVPP  1000u
#define UI_GEN_INICIAL_OFFSET_MV      0

#endif /* _UI_CONFIG_H_ */
