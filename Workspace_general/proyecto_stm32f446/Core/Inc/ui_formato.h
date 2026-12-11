/*
 * ui_formato.h
 *
 * Formato de magnitudes para la interfaz, en punto fijo: los valores se
 * escalan con float (simple precision, la FPU del M4; nunca double) y se
 * imprimen con enteros (nada de %f: costaria ~8 KB y una opcion del
 * linker). Modulo puro: no usa la HAL ni el display.
 *
 * Mediciones: 4 cifras significativas y autorrango con prefijos SI
 * (p, n, mu, m, -, k, M). Si el valor es invalido (0, negativo, NaN, Inf)
 * o no entra en los prefijos permitidos con 4 cifras, se muestra con
 * guiones (UI_FMT_GUIONES). El redondeo puede pasar al prefijo siguiente:
 * 999,96 uH -> "1.000 mH".
 *
 * Las salidas usan los glifos TFT_MU y TFT_OHM (ver ili9341_font.h).
 */

#ifndef _UI_FORMATO_H_
#define _UI_FORMATO_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "interfaz.h"   /* interfaz_ajuste_def_t */

#define UI_FMT_GUIONES   "----"

/* Largo maximo (sin el '\0') de cada salida completa: dimensionan los
 * campos de las pantallas */
#define UI_FMT_MAX_L          8u   /* "999.9 nH"   */
#define UI_FMT_MAX_F0         9u   /* "999.9 kHz"  */
#define UI_FMT_MAX_R          8u   /* "999.9 mO"   */
#define UI_FMT_MAX_C          8u   /* "999.9 pF"   */
#define UI_FMT_MAX_Q          5u   /* "123.4"      */
#define UI_FMT_MAX_AMPLITUD   8u   /* "10.0 Vpp"   */
#define UI_FMT_MAX_OFFSET     6u   /* "+5.0 V"     */
#define UI_FMT_MAX_FREC_GEN  10u   /* "1000000 Hz" */
#define UI_FMT_MAX_AJUSTE     6u   /* "100 %", "OFF"; mas largo: el campo
                                      se llena de '#' */
#define UI_FMT_MAX_NUMERO     5u   /* "47.00", "1234", "----" */
#define UI_FMT_MAX_UNIDAD     3u   /* "kHz", TFT_MU "H", "m" TFT_OHM */

/* Numero y unidad por separado (para el valor grande de las mediciones) */
typedef struct {
  char numero[UI_FMT_MAX_NUMERO + 1u];   /* "47.00", "1234" o "----"     */
  char unidad[UI_FMT_MAX_UNIDAD + 1u];   /* prefijo + unidad, o "" si no
                                            es valido                     */
} ui_cantidad_t;

/*
 * Autorrango con 4 cifras significativas. exp_min y exp_max son los
 * exponentes de los prefijos permitidos (multiplos de 3, de -12 a 9).
 * Devuelve false (y guiones) si el valor no es valido o no entra.
 */
bool ui_fmt_ingenieria(ui_cantidad_t *q, float valor, int8_t exp_min, int8_t exp_max,
                       const char *unidad);

/* Magnitudes de la medicion: texto completo "numero unidad" (o guiones).
 * n = tamano de dst (con el '\0'). */
void ui_fmt_inductancia(char *dst, size_t n, float henrios);   /* nH .. H      */
void ui_fmt_frecuencia(char *dst, size_t n, float hz);         /* Hz .. MHz    */
void ui_fmt_resistencia(char *dst, size_t n, float ohm);       /* mOhm, Ohm    */
void ui_fmt_reactancia(char *dst, size_t n, float ohm);        /* mOhm .. kOhm */
void ui_fmt_capacidad(char *dst, size_t n, float faradios);    /* pF .. uF     */
/* Q sin unidad: 4 cifras desde 1 ("1.000" .. "9999"); debajo de 1 con 3
 * decimales ("0.500") */
void ui_fmt_q(char *dst, size_t n, float q);

/* Generador (enteros) */
void ui_fmt_amplitud(char *dst, size_t n, uint16_t mvpp);  /* "1.0 Vpp", "10.0 Vpp"      */
void ui_fmt_offset(char *dst, size_t n, int16_t mv);       /* "+0.5 V", " 0.0 V", "-5.0 V" */
void ui_fmt_frec_gen(char *dst, size_t n, uint32_t hz);    /* "1000 Hz"                   */

/* Ajuste (tabla de interfaz.h): el texto del valor ("ON") o el numero con
 * la unidad ("70 %"); guiones si d es NULL o v no es valido (fuera de
 * rango o del paso) */
void ui_fmt_ajuste(char *dst, size_t n, const interfaz_ajuste_def_t *d, int32_t v);

#endif /* _UI_FORMATO_H_ */
