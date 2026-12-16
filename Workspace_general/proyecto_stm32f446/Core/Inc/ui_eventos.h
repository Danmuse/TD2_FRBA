/*
 * ui_eventos.h
 *
 * Senales del objeto activo de la interfaz (ui_maquina). Los eventos del
 * framework son de 1 byte y sin parametros; las senales de usuario
 * empiezan en SIG_USER. Los datos viajan aparte, en los buzones de
 * interfaz.c: el evento solo avisa que hay algo nuevo.
 *
 * Origen:
 *  - TimeEvent (TimeEvent_run_iteration, una vez por ms desde app_tick);
 *  - el muestreo de 1 ms (encoder, pulsador y terminal) y
 *    interfaz_entrada(): los giros y PULSAR;
 *  - los setters de interfaz.h: los datos (a lo sumo uno pendiente por
 *    tipo).
 *
 * Van a la maquina A (pantalla) salvo EV_TEMPERATURA, EV_BATERIA,
 * EV_ENC_CICLO y EV_ENC_FIN, que van a la maquina B (encabezado).
 */

#ifndef _UI_EVENTOS_H_
#define _UI_EVENTOS_H_

#include "statemachine.h"   /* SIG_USER */

enum ui_senal {
  EV_MUESTREO = SIG_USER,       /*  4: cada 1 ms: encoder, pulsador, terminal */
  EV_GIRO_HORARIO,              /*  5: siguiente / sumar                    */
  EV_GIRO_ANTIHORARIO,          /*  6: anterior / restar                    */
  EV_PULSAR,                    /*  7: actuar                               */
  EV_TIMEOUT,                   /*  8: splash e ilustracion (1 s); seguridad
                                       de la medicion (30 s)                */
  EV_PARPADEO,                  /*  9: parpadeo del valor en edicion        */
  EV_MED_DATOS,                 /* 10: progreso, resultado o error          */
  EV_GEN_ESTADO,                /* 11: el generador cambio por su cuenta    */
  EV_AJUSTE,                    /* 12: un modulo cambio un ajuste           */
  EV_TEMPERATURA,               /* 13: B: nueva lectura                     */
  EV_BATERIA,                   /* 14: B: nuevo estado                      */
  EV_ENC_CICLO,                 /* 15: B: fin de los 3 s de la bateria      */
  EV_ENC_FIN,                   /* 16: B: fin del 1 s de la temperatura     */
  EV_FIN_SENALES                /* cantidad (solo para tests)               */
  // EV_GRADIENTE
};

#endif /* _UI_EVENTOS_H_ */
