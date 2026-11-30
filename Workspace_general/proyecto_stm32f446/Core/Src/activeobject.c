/*
 * activeobject.c
 *
 * Created: 2/2/2025 11:04:18
 *  Author: fnunez
 */ 

// #include <asf.h>
#include "activeobject.h"

void ActiveObject_start(ActiveObject_t * const me, Event_t *buf, uint32_t const arraySize) 
{
	assert_param(me!=NULL);

	EventQueue_constructor(&me->m_eventQueue, buf, arraySize);
	StateMachine_init(&me->m_super);
}

void ActiveObject_send_event(ActiveObject_t * const me, Event_t const e) 
{
	
	assert_param(me!=NULL);
	
	// cpu_irq_enter_critical();
	__disable_irq();
	EventQueue_enqueue(&me->m_eventQueue, e);
	// cpu_irq_leave_critical();
	__enable_irq();
}

Event_t ActiveObject_get_event(ActiveObject_t * const me) 
{
	Event_t aux;
	// cpu_irq_enter_critical();
	__disable_irq();
	if( EventQueue_dequeue(&me->m_eventQueue, &aux) == 0 )
	{
		aux = SIG_NONE;
	}
	// cpu_irq_leave_critical();
	__enable_irq();
	return aux;
}
