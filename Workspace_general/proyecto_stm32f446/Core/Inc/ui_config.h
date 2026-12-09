/*
 * ui_config.h
 *
 * Configuracion de la interfaz: maquina (placa o Nucleo), pulsador,
 * tiempos y rangos. Lo marcado PROVISORIO se va a redefinir cuando esten
 * los drivers reales.
 */

#ifndef _UI_CONFIG_H_
#define _UI_CONFIG_H_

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

/* ------------------------------------------------------------------ */
/* Pulsador SW_ENC (PC13)                                              */
/* ------------------------------------------------------------------ */

/* En la placa cierra a 3V3 (activo en alto, R56 a GND). En la Nucleo
 * es el pulsador B1, activo en bajo. */
#ifdef PRUEBAS_NUCLEO
#define UI_PULSADOR_ACTIVO_BAJO    1
#else
#define UI_PULSADOR_ACTIVO_BAJO    0
#endif

#define UI_ANTIRREBOTE_MS          25u    /* nivel estable (20-30 ms)          */
#define UI_PULSACION_LARGA_MS      2000u  /* corta < 2 s <= larga              */
#define UI_PULSACION_MUY_LARGA_MS  5000u  /* larga < 5 s <= muy larga          */

/* ------------------------------------------------------------------ */
/* Tiempos de las pantallas (TimeEvent, en ms)                         */
/* ------------------------------------------------------------------ */

#define UI_REFRESCO_MS             250u   /* datos a 4 Hz                      */
#define UI_SPLASH_MS               1000u
#define UI_ILUSTRACION_MS          1000u
#define UI_PARPADEO_VISIBLE_MS     850u   /* como el prototipo                 */
#define UI_PARPADEO_OCULTO_MS      230u
#define UI_MENSAJE_MS              1500u  /* "TURN OFF FIRST"                  */
#define UI_BATERIA_FILTRO_MS       2000u  /* el nivel mostrado cambia si el
                                             nuevo se mantiene este tiempo     */
#define UI_BATERIA_FIN_CARGA_MS    2000u  /* al terminar la carga, espera
                                             maxima a que el nivel se repita   */

/* Cola de eventos de la interfaz. Se despacha despues de cada ms: el
 * peor caso son ~7 eventos (4 TimeEvent + el pulsador). */
#define UI_COLA_EVENTOS            32u

/* ------------------------------------------------------------------ */
/* Generador: rangos PROVISORIOS (hasta tener el hardware real)        */
/* ------------------------------------------------------------------ */

#define UI_GEN_AMPLITUD_MIN_MVPP   100u    /* PROVISORIO: 0,1 Vpp      */
#define UI_GEN_AMPLITUD_MAX_MVPP   10000u  /* PROVISORIO: 10,0 Vpp     */
#define UI_GEN_AMPLITUD_PASO_MVPP  100u    /* PROVISORIO: 0,1 V        */
#define UI_GEN_OFFSET_MIN_MV       (-5000) /* PROVISORIO: -5,0 V       */
#define UI_GEN_OFFSET_MAX_MV       5000    /* PROVISORIO: +5,0 V       */
#define UI_GEN_OFFSET_PASO_MV      100     /* PROVISORIO: 0,1 V        */
#define UI_GEN_FRECUENCIA_MIN_HZ   1u      /* PROVISORIO               */
#define UI_GEN_FRECUENCIA_MAX_HZ   1000000u/* PROVISORIO: 1 MHz        */
#define UI_GEN_EXPONENTE_MAX       5u      /* multiplicador x10^0..x10^5 */

/* Valores iniciales del generador */
#define UI_GEN_INICIAL_FRECUENCIA_HZ  1000u
#define UI_GEN_INICIAL_EXPONENTE      3u
#define UI_GEN_INICIAL_AMPLITUD_MVPP  1000u
#define UI_GEN_INICIAL_OFFSET_MV      0

#endif /* _UI_CONFIG_H_ */
