/*
 * inductometer.h
 *
 *  Created on: Dec 12, 2026
 *      Author: ddimodica
 */

#ifndef __INDUCTOMETER_H_
#define __INDUCTOMETER_H_

#include "GenFunctions.h"

#define EXCITE_STEP_MS  5000u

typedef enum { EXCITE_OK, EXCITE_ERROR_DAC, EXCITE_ERROR_NULL_PTR, EXCITE_ERROR_WAKING, EXCITE_ERROR_WAVING, EXCITE_ERROR_FREC } Excite_Status_t;

Excite_Status_t exciteLC(AD983x_Handle_t *generador, GPIO_Output_t pin_enable_gen, GPIO_Output_t pin_enable_opa);

#endif /* __INDUCTOMETER_H_ */
