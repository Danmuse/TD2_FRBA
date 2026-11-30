/*
 * eventqueue.c
 *
 * Created: 31/1/2025 16:53:55
 *  Author: fnunez
 */ 

// #include <asf.h>
#include "eventqueue.h"

#define FORWARD_POINTER(p_) ( p_ == &(me->m_buffer[me->m_arraySize-1]) ? (p_ = me->m_buffer) : (p_++) )

void EventQueue_constructor(EventQueue_t * const me, Event_t *buf, uint32_t const arraySize) 
{
	assert_param(me!=NULL);
	assert_param(buf!=NULL);
	assert_param(arraySize > 0);
	
	me->m_buffer = buf;
	me->m_front  = buf;
	me->m_back = buf;
	me->m_arraySize = arraySize;
	me->m_size = 0;
}

void EventQueue_enqueue(EventQueue_t * const me, Event_t const e) 
{
	assert_param(me!=NULL);
	
#if EVENT_QUEUE_MODE == EVENT_QUEUE_MODE_FIFO
	assert_param(EventQueue_is_full(me) == 0);
	
#elif EVENT_QUEUE_MODE == EVENT_QUEUE_MODE_CIRCULAR_BUFFER
	if(EventQueue_is_full(me))
	{
		FORWARD_POINTER(me->m_front);
		me->m_size--;
	}
#else
	#error "Invalid mode EventQueue."
#endif

	*(me->m_back) = e;
	FORWARD_POINTER(me->m_back);
	me->m_size++;	
}

// Si est� vac�a devuelve FALSE
// Si no est� vac�a devuelve TRUE
uint8_t EventQueue_dequeue(EventQueue_t * const me, Event_t * const e)
{
	uint8_t ret = 1;
	
	assert_param(me!=NULL);
	assert_param(e!=NULL);
	
	if(!EventQueue_is_empty(me)) 
	{
		(*e) = *(me->m_front);
		FORWARD_POINTER(me->m_front);
		me->m_size--;
	}
	else 
	{
		ret = 0;
	}
	
	return ret;
}

uint8_t EventQueue_is_empty(EventQueue_t * const me)
{
	assert_param(me!=NULL);
	return (me->m_size == 0) ? 1 : 0;
}

uint8_t EventQueue_is_full(EventQueue_t * const me)
{
	assert_param(me!=NULL);
	return (me->m_size == me->m_arraySize) ? 1 : 0;
}
