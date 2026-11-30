/*
 * codeprofiler.c
 *
 * Created: 22/6/2025 17:06:36
 *  Author: fnunez
 */ 

#include "codeprofiler.h"

#ifndef NENABLE_CODE_PROFILER

#define CodeProilfer_get_index() (l_index);

static uint32_t l_logTimestamp[LEN_CODE_PROFILER_LOG];
static uint8_t l_logTag[LEN_CODE_PROFILER_LOG];
static uint32_t l_index = 0;

void CodeProfiler_init(void)
{
	uint32_t i;
		
	for(i = 0; i < LEN_CODE_PROFILER_LOG; i++)
	{
		//l_log[i].m_tag = 0;
		//l_log[i].m_timestamp = 0;
		l_logTag[i] = 0;
		l_logTimestamp[i] = 0;
	}
		
	l_index = 0;
		
	INIT_CYCLE_COUNTER();
	ENABLE_CYCLE_COUNTER();
}

void CodeProfiler_start(void)
{
	uint32_t i;
		
	for(i = 0; i < LEN_CODE_PROFILER_LOG; i++)
	{
		//l_log[i].m_tag = 0;
		//l_log[i].m_timestamp = 0;
		l_logTag[i] = 0;
		l_logTimestamp[i] = 0;
	}
		
	l_index = 0;
		
	RESET_CYCLE_COUNTER();
}

void CodeProfiler_add_entry(uint8_t tag)
{
	cpu_irq_enter_critical();
	if(l_index>=LEN_CODE_PROFILER_LOG)
	{
		l_index = 0;
	}

	l_logTimestamp[l_index] = GET_CYCLE_COUNTER();
	l_logTag[l_index] = tag;
	l_index++;
	
	cpu_irq_leave_critical();
}
#endif

