/*
 * inductometer.h
 *
 *  Created on: Dec 12, 2026
 *      Author: ddimodica
 */

#ifndef __INDUCTOMETER_H
#define __INDUCTOMETER_H

#include "GenFunctions.h"
#include "lc_sweep.h"

#define EXCITE_STEP_MS  250u

typedef enum {
    EXCITE_OK = 0,
    EXCITE_RUNNING,
    EXCITE_ERROR_ADC,
    EXCITE_ERROR_DAC,
    EXCITE_ERROR_NULL_PTR,
    EXCITE_ERROR_WAKING,
    EXCITE_ERROR_WAVING,
    EXCITE_ERROR_FREC
} Excite_Status_t;

Excite_Status_t exciteLC(AD983x_Handle_t *generador, GPIO_Output_t pin_enable_gen,
                         GPIO_Output_t pin_enable_opa, GPIO_Output_t *pins_enable_caps,
                         uint16_t total_pins_caps);
void exciteLC_Abort(void);
bool exciteLC_GetResult(LcSweepResult_t *out);

#endif /* __INDUCTOMETER_H */
