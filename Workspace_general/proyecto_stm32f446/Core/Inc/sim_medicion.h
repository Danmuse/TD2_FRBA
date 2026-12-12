/*
 * sim_medicion.h
 *
 * Simulador de la medicion (inductometro y Q-metro): PLANTILLA de un
 * modulo conectado a la interfaz. Es un objeto activo propio y de la
 * interfaz usa solo interfaz.h (guia en CONTEXTO.md).
 *
 *   SIM_REPOSO     --iniciar()-------------------------> SIM_BARRIENDO
 *   SIM_BARRIENDO  cada 100 ms: progreso + 5 % (interfaz_med_progreso);
 *                  en 100 %: publica el caso siguiente -> SIM_REPOSO
 *                  detener() -> SIM_REPOSO
 *
 * Los casos rotan, uno por medicion: 47 uH, 100 uH, 10 mH (resultado con
 * f0, C, Rs, Q y X_L calculados como lo haria el instrumento), OUT OF
 * RANGE y NO INDUCTOR. Registra por USART2 cada barrido ("SIM ...").
 *
 * Con PRUEBAS_NUCLEO (la Nucleo no tiene MCP9808) simula tambien la
 * temperatura: cada 500 ms llama a interfaz_temperatura con un valor que
 * sube de 22 a 66 grados y baja (pasa el limite de 60: el numero se ve en
 * rojo), durante 40 s; despues 20 s sin lecturas (el encabezado deja de
 * alternar) y vuelve a empezar.
 */

#ifndef _SIM_MEDICION_H_
#define _SIM_MEDICION_H_

#define SIM_MED_PASO_MS          100u
#define SIM_MED_PASO_PORCIENTO   5u
#define SIM_TEMP_PERIODO_MS      500u

/* Arranca el objeto activo y registra sus operaciones en la interfaz.
 * Despues de ui_maquina_iniciar (app_iniciar). */
void sim_medicion_iniciar(void);

/* Despacha sus eventos (app_tick, despues de cada TimeEvent_run_iteration) */
void sim_medicion_despachar(void);

#endif /* _SIM_MEDICION_H_ */
