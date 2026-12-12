/*
 * dwt.h
 *
 *  Created on: Sep 16, 2026
 *      Author: Juan
 */

#ifndef INC_DWT_H_
#define INC_DWT_H_
#define dwt_inicializar()	(DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk)
#define dwt_reset()		  	(DWT->CYCCNT=0)
#define dwt_read()		  	(DWT->CYCCNT)

#endif /* INC_DWT_H_ */
