/*
 * srv_medicion.h
 *
 * Servicio de medicion de L y Q. Las pantallas del inductometro y del
 * Q-metro solo usan estas funciones; hoy las implementa un stub que
 * simula el barrido (srv_medicion_stub.c).
 *
 * Metodo (para la implementacion real): RLC serie con R86 (100 Ohm), el
 * inductor y uno de los 4 capacitores del banco (EN_FSTCAP..EN_FTHCAP,
 * valores provisorios). Se barre la frecuencia con el generador; en la
 * resonancia la tension de la rama es minima. Resultados:
 *     f0,   L = 1 / ((2 pi f0)^2 C),   Rs,   Q = 2 pi f0 L / Rs
 *
 * Magnitudes en float (simple precision, unidades SI); la interfaz las
 * formatea con enteros (ui_formato).
 */

#ifndef _SRV_MEDICION_H_
#define _SRV_MEDICION_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum {
  SRV_MED_INACTIVO = 0,
  SRV_MED_BARRIENDO,         /* con progreso 0..100                    */
  SRV_MED_LISTO,             /* hay resultado                          */
  SRV_MED_FUERA_DE_RANGO,
  SRV_MED_SIN_INDUCTOR
} srv_med_estado_t;

typedef struct {
  float f0_hz;               /* frecuencia de resonancia [Hz]          */
  float c_f;                 /* capacitor del banco usado [F]          */
  float l_h;                 /* inductancia [H]                        */
  float rs_ohm;              /* resistencia serie [Ohm]                */
  float q;                   /* factor de calidad                      */
} srv_med_resultado_t;

/* Empieza una medicion (barrido). Si habia una en curso, la reinicia. */
void srv_med_iniciar(void);

/* Corta la medicion en curso (al salir de la pantalla) */
void srv_med_detener(void);

/* Estado actual; si progreso no es NULL, devuelve 0..100 (100 al
 * terminar) */
srv_med_estado_t srv_med_estado(uint8_t *progreso);

/* Resultado de la ultima medicion; false si el estado no es LISTO */
bool srv_med_resultado(srv_med_resultado_t *r);

#endif /* _SRV_MEDICION_H_ */
