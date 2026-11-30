/*
 * timeevent.c
 *
 * Created: 19/5/2025 12:18:48
 *  Author: fnunez
 */ 

// #include <asf.h>
#include "timeevent.h"

#define IS_ARMED(me_) (((me_)->m_prev)!=NULL)

static TimeEvent_t *l_timeEventsList = NULL;

void TimeEvent_constructor(TimeEvent_t * const me, Event_t e)
{
	assert_param(me!=NULL);

	me->m_next         = NULL;
	me->m_prev         = NULL;

	me->m_event        = e;
	me->m_activeObject = NULL;
	me->m_count        = 0;
	me->m_period       = 0;
}

// Configura el per�odo y el active object destino del time event. Lo inserta en la lista
// doblemente enlazada.
void TimeEvent_add(TimeEvent_t * const me, ActiveObject_t * const activeObject, uint32_t delay, uint32_t period)
{
	assert_param( (me!=NULL) && (activeObject!=NULL) &&
	(delay > 0) &&               // El delay debe ser mayor a 0
	(me->m_event >= SIG_USER) && // El evento debe ser valido
	(!IS_ARMED(me) ));           // El evento no debe estar armed, eso se verifica viendo que el puntero sea NULL.

	// Se configura el per�odo y el activeobject destino.
	// cpu_irq_enter_critical();
	__disable_irq();
	me->m_count        = delay;
	me->m_period       = period;
	me->m_activeObject = activeObject;

	// Se inserta el elemento al principio de la lista doblemente enlazada.
	me->m_prev = me;
	
	me->m_next = l_timeEventsList;
	if(l_timeEventsList != NULL)
	{
		l_timeEventsList->m_prev = me;
	}
	l_timeEventsList = me;
	//cpu_irq_leave_critical();
	__enable_irq();
}

// Realiza la baja del time event de la lista doblemente enlazada.
// Si el evento se encontraba armed --> devuelve TRUE, sino FALSE.
uint8_t TimeEvent_delete(TimeEvent_t * const me)
{
	uint8_t wasArmed;

	assert_param(me!=NULL);

	// Se verifica que el evento se encuentra armed.
	// cpu_irq_enter_critical();
	__disable_irq();
	if(IS_ARMED(me))
	{
		wasArmed = 1;

		// Caso donde se quiere eliminar el primer elemento de la lista.
		if(me == l_timeEventsList)
		{
			l_timeEventsList = me->m_next;
		}
		// Otro caso.
		else
		{
			// Caso donde se quiere eliminar un elemento de la lista que no
			// es el �ltimo elemento.
			if(me->m_next != NULL)
			{
				me->m_next->m_prev = me->m_prev;
			}
			me->m_prev->m_next = me->m_next;
		}
		me->m_prev = NULL;
		me->m_next = NULL;
	}
	else
	{
		wasArmed = 0;
	}
	// cpu_irq_leave_critical();
	__enable_irq();
	return wasArmed;
}

// Esta funci�n vuelve a setear el delay de un evento. Si el evento
// NO estaba armed --> se configura y se armea. La idea es que esta
// funci�n sea como un watchdog update pero para los eventos temporales.
uint8_t TimeEvent_update(TimeEvent_t * const me, uint32_t delay)
{
	uint8_t isArmed;
	
	assert_param( (me!=NULL) && (me->m_activeObject!=NULL) &&
	(delay > 0) &&               // El delay debe ser mayor a 0
	(me->m_event >= SIG_USER) ); // El evento no debe estar armed, eso se verifica viendo que el puntero sea NULL.

	// Si el evento no estaba armed --> se lo armea con el nuevo delay.
	// cpu_irq_enter_critical();
	__disable_irq();
	if(!IS_ARMED(me))
	{
		isArmed = 0;
		TimeEvent_add(me, me->m_activeObject, delay, me->m_period);
	}
	// Si el evento s� estaba armed --> simplemente se le actualiza el campo delay.
	else
	{
		isArmed = 1;
		me->m_count = delay;
	}
	
	// cpu_irq_leave_critical();
	__enable_irq();
	return isArmed;
}

// Funci�n que se debe llamar de forma peri�dica en cada tick. Se recorre toda la lista
// y para cada evento que llegue su cuenta a 0, se dispatchea el evento asociado al
// active object correspondiente.
void TimeEvent_run_iteration(void)
{
	TimeEvent_t *iter;

	// Se recorre toda la lista desde el inicio hasta el final.
	// cpu_irq_enter_critical();
	__disable_irq();
	iter = l_timeEventsList;
	while(iter!=NULL)
	{
		// Si el contador llega a 0:
		if(--(iter->m_count) == 0)
		{
			// Si se trata de un evento peri�dico --> se vuelve a cargar el valor del contador
			if(iter->m_period != 0)
			{
				iter->m_count = iter->m_period;
			}
			// Si no es peri�dico --> se elimina de la lista
			else
			{
				TimeEvent_delete(iter);
			}
			// Se dispatchea el evento asociado.
			// cpu_irq_leave_critical();
			__disable_irq();
			ActiveObject_send_event(iter->m_activeObject, iter->m_event);
			// cpu_irq_enter_critical();
			__enable_irq();
		}
		iter = iter->m_next;
	}
	// cpu_irq_leave_critical();
	__enable_irq();
}
