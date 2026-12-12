/*
 * codeprofiler.h
 *
 * Created: 2/6/2025 16:02:23
 */ 


#ifndef __CODEPROFILER_H
#define __CODEPROFILER_H

// #include <asf.h>

#define NENABLE_CODE_PROFILER

#define LEN_CODE_PROFILER_LOG 1000

// Habilita el DWT y la ITM
#define INIT_CYCLE_COUNTER()   (CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk)

// Este define es solo para que no haya que andar borrando en todo el c�digo los llamados a 
// CodeProfiler_add_entry()
#ifdef NENABLE_CODE_PROFILER
	#define CODE_PROFILER_INIT()
	#define CODE_PROFILER_START()
	#define CODE_PROFILER_ADD_ENTRY(tag_)
#else	
	// ====================================================================================
	// CYCCNT: sirve para leer el contador que cuenta los ciclos de clock que pasaron.
	#define RESET_CYCLE_COUNTER()  (DWT->CYCCNT = 0)
	#define ENABLE_CYCLE_COUNTER() (DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk)
	#define GET_CYCLE_COUNTER()    (DWT->CYCCNT)

	void CodeProfiler_init      ( void );
	void CodeProfiler_start     ( void );
	void CodeProfiler_add_entry ( uint8_t tag );
	
	#define CODE_PROFILER_INIT() (CodeProfiler_init())
	#define CODE_PROFILER_START() (CodeProfiler_start())
	#define CODE_PROFILER_ADD_ENTRY(tag_) (CodeProfiler_add_entry(tag_))
#endif

#endif /* __CODEPROFILER_H */
