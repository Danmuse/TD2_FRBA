/*
 * timeevent.h
 *
 * Created: 19/5/2025 12:01:57
 */ 


#ifndef __TIMEEVENT_H
#define __TIMEEVENT_H

#include <stdint.h>
#include "activeobject.h"

// Los time events son nodos de una lista doblemente enlazada. En cada llamado a 
// TimeEvent_run_iteration() se recorre toda la lista de inicio a fin para ver
// qu� eventos hay que publicar.
// 
// A diferencia de un tipo de dato lista convencional, esta no crea los nodos.
// Cuando se quiere insertar un elemento uno debe pasarle un puntero a ese 
// nodo y la funci�n TimeEvent_add() lo �nico que hace es incorporar ese 
// nodo, pasado como puntero, en la lista. Por eso es importante que esos nodos
// se mantengan en memoria!
//
// �Por qu� se usa una lista doblemente enlazada en vez de una lista
// simplemente enlazada? --> porque la operaci�n de "baja" de la lista
// (realizada con TimeEvent_delete()) se vuelve O(1), mientras que para
// una lista simplemente enlazada, la operaci�n es O(n) (pensalo, qu� pasa
// si quer�s eliminar un nodo de una lista simplemente enlazada y ese nodo
// se encuentra en la �ltima oposici�n?)
struct TimeEvent_t
{
	struct TimeEvent_t *m_next;
	struct TimeEvent_t *m_prev;

	Event_t             m_event;
	ActiveObject_t     *m_activeObject;
	uint32_t            m_count;
	uint32_t            m_period;
};

typedef struct TimeEvent_t TimeEvent_t;

void   TimeEvent_constructor   ( TimeEvent_t * const me, Event_t event );
void   TimeEvent_add           ( TimeEvent_t * const me, ActiveObject_t * const activeObject, uint32_t delay, uint32_t period );
uint8_t TimeEvent_update        ( TimeEvent_t * const me, uint32_t delay );
uint8_t TimeEvent_delete        ( TimeEvent_t * const me );
void   TimeEvent_run_iteration ( void );



#endif /* __TIMEEVENT_H */
