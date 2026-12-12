#include "MCP4725Ax.h"
#include "AD983x.h"

#define EXCITE_STEP_MS  5000u

typedef enum{ EXCITE_OK, EXCITE_ERROR_DAC, EXCITE_ERROR_NULL_PTR, EXCITE_ERROR_WAKING, EXCITE_ERROR_WAVING, EXCITE_ERROR_FREC } Excite_Status_t;

Excite_Status_t exciteLC(AD983x_Handle_t *generador)
{
    if(generador == NULL) return EXCITE_ERROR_NULL_PTR;

    HAL_GPIO_WritePin(EN_OPAMP_GPIO_Port, EN_OPAMP_Pin, GPIO_PIN_RESET);

    if( setVoltage(analogMCPA0_agnd, 3767, false) != ANALOG_HIGH ) return EXCITE_ERROR_DAC;       // 4.6 V, ajusta Vo a 0.66 Vpp, y AMP_OUTPUT a 2Vpp

    if( setVoltage(analogMCPA0_avdd, 279, false)  != ANALOG_HIGH ) // 340mv, ajusta la componente de DC a 0V
    {
        excite_safe(generador);
        return EXCITE_ERROR_DAC;      
    }

    HAL_Delay(1); 

    if( AD983x_Wake(generador) != AD983X_STATUS_OK)
    {
        excite_safe(generador);
        return EXCITE_ERROR_WAKING;
    }
     
    HAL_Delay(1);   // tiempo para que se estabilice el CLK

    if( AD983x_SetWaveform(generador, AD983X_WAVE_SINE) !=  AD983X_STATUS_OK) 
    {
        excite_safe(generador);
        return EXCITE_ERROR_WAVING;
    }

    static const uint32_t freqs[] = { 100, 1000, 10000, 100000, 1000000 };
    
    for (uint32_t i = 0; i < (sizeof(freqs) / sizeof(freqs[0])); i++)
    {
  
        if (AD983x_SetFrequencyHz(generador, AD983X_REG_0, freqs[i]) != AD983X_STATUS_OK) 
        {
            excite_safe(generador);
            return EXCITE_ERROR_FREC;
        }
        if (i == 0) HAL_GPIO_WritePin(EN_OPAMP_GPIO_Port, EN_OPAMP_Pin, GPIO_PIN_SET);
        HAL_Delay(EXCITE_STEP_MS);
    }

    excite_safe(generador);
    return EXCITE_OK;
}

static void excite_safe(AD983x_Handle_t *g)
{
    HAL_GPIO_WritePin(EN_OPAMP_GPIO_Port, EN_OPAMP_Pin, GPIO_PIN_RESET);
    AD983x_DeepSleep(g);
}
