/*
 * ui_eventos.h
 *
 * Senales del objeto activo de la interfaz. Los eventos del framework son
 * de 1 byte y sin parametros; las senales de usuario empiezan en SIG_USER.
 *
 * Origen:
 *  - pulsador (ui_entrada, muestreado desde el bucle principal);
 *  - TimeEvent (TimeEvent_run_iteration, una vez por ms desde el bucle).
 *
 * Encoder: los giros estan RESERVADOS (todavia no los genera nadie ni se
 * manejan). Mapeo previsto:
 *   giro horario     = opcion siguiente / +1 paso del valor en edicion
 *   giro antihorario = opcion anterior  / -1 paso del valor en edicion
 *   pulsar           = lo mismo que hoy con B1: SW_ENC ES el pulsador del
 *                      encoder (corta, larga y muy larga, mismos umbrales)
 */

#ifndef _UI_EVENTOS_H_
#define _UI_EVENTOS_H_

#include "statemachine.h"   /* SIG_USER */

enum ui_senal {
  EV_PULSADOR_ABAJO = SIG_USER, /*  4: pulsacion confirmada (antirrebote) */
  EV_UMBRAL_LARGO,              /*  5: sigue apretado y cruzo 2 s         */
  EV_UMBRAL_MUY_LARGO,          /*  6: sigue apretado y cruzo 5 s         */
  EV_PULSACION_CORTA,           /*  7: solto antes de 2 s                 */
  EV_PULSACION_LARGA,           /*  8: solto entre 2 y 5 s                */
  EV_PULSACION_MUY_LARGA,       /*  9: solto despues de 5 s               */
  EV_GIRO_HORARIO,              /* 10: reservado (encoder)                */
  EV_GIRO_ANTIHORARIO,          /* 11: reservado (encoder)                */
  EV_REFRESCO,                  /* 12: periodico, datos a 4 Hz            */
  EV_TIMEOUT,                   /* 13: 1 s del splash o de la ilustracion */
  EV_PARPADEO,                  /* 14: parpadeo del valor en edicion      */
  EV_FIN_MENSAJE,               /* 15: fin de un aviso ("TURN OFF FIRST") */
  EV_FIN_SENALES                /* cantidad (solo para tests)             */
};

#endif /* _UI_EVENTOS_H_ */
