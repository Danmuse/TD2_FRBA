################################################################################
# Automatically-generated file. Do not edit!
# Toolchain: GNU Tools for STM32 (13.3.rel1)
################################################################################

# Add inputs and outputs from these tool invocations to the build variables 
C_SRCS += \
../Core/Src/AD983x.c \
../Core/Src/FFT.c \
../Core/Src/GenFunciones.c \
../Core/Src/MCP4725Ax.c \
../Core/Src/MCP9808.c \
../Core/Src/activeobject.c \
../Core/Src/codeprofiler.c \
../Core/Src/eventqueue.c \
../Core/Src/holdingregobservers.c \
../Core/Src/ili9341.c \
../Core/Src/ili9341_font.c \
../Core/Src/ili9341_gfx.c \
../Core/Src/main.c \
../Core/Src/rotaryEncoder.c \
../Core/Src/statemachine.c \
../Core/Src/stm32f4xx_hal_msp.c \
../Core/Src/stm32f4xx_it.c \
../Core/Src/syscalls.c \
../Core/Src/sysmem.c \
../Core/Src/system_stm32f4xx.c \
../Core/Src/tft_app.c \
../Core/Src/tft_image.c \
../Core/Src/tft_pantallas.c \
../Core/Src/tft_ui.c \
../Core/Src/timeevent.c \
../Core/Src/utils.c \
../Core/Src/w25qxx.c 

OBJS += \
./Core/Src/AD983x.o \
./Core/Src/FFT.o \
./Core/Src/GenFunciones.o \
./Core/Src/MCP4725Ax.o \
./Core/Src/MCP9808.o \
./Core/Src/activeobject.o \
./Core/Src/codeprofiler.o \
./Core/Src/eventqueue.o \
./Core/Src/holdingregobservers.o \
./Core/Src/ili9341.o \
./Core/Src/ili9341_font.o \
./Core/Src/ili9341_gfx.o \
./Core/Src/main.o \
./Core/Src/rotaryEncoder.o \
./Core/Src/statemachine.o \
./Core/Src/stm32f4xx_hal_msp.o \
./Core/Src/stm32f4xx_it.o \
./Core/Src/syscalls.o \
./Core/Src/sysmem.o \
./Core/Src/system_stm32f4xx.o \
./Core/Src/tft_app.o \
./Core/Src/tft_image.o \
./Core/Src/tft_pantallas.o \
./Core/Src/tft_ui.o \
./Core/Src/timeevent.o \
./Core/Src/utils.o \
./Core/Src/w25qxx.o 

C_DEPS += \
./Core/Src/AD983x.d \
./Core/Src/FFT.d \
./Core/Src/GenFunciones.d \
./Core/Src/MCP4725Ax.d \
./Core/Src/MCP9808.d \
./Core/Src/activeobject.d \
./Core/Src/codeprofiler.d \
./Core/Src/eventqueue.d \
./Core/Src/holdingregobservers.d \
./Core/Src/ili9341.d \
./Core/Src/ili9341_font.d \
./Core/Src/ili9341_gfx.d \
./Core/Src/main.d \
./Core/Src/rotaryEncoder.d \
./Core/Src/statemachine.d \
./Core/Src/stm32f4xx_hal_msp.d \
./Core/Src/stm32f4xx_it.d \
./Core/Src/syscalls.d \
./Core/Src/sysmem.d \
./Core/Src/system_stm32f4xx.d \
./Core/Src/tft_app.d \
./Core/Src/tft_image.d \
./Core/Src/tft_pantallas.d \
./Core/Src/tft_ui.d \
./Core/Src/timeevent.d \
./Core/Src/utils.d \
./Core/Src/w25qxx.d 


# Each subdirectory must supply rules for building sources it contributes
Core/Src/%.o Core/Src/%.su Core/Src/%.cyclo: ../Core/Src/%.c Core/Src/subdir.mk
	arm-none-eabi-gcc "$<" -mcpu=cortex-m4 -std=gnu11 -g3 -DDEBUG -DUSE_HAL_DRIVER -DSTM32F446xx -c -I../Core/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc -I../Drivers/STM32F4xx_HAL_Driver/Inc/Legacy -I../Drivers/CMSIS/Device/ST/STM32F4xx/Include -I../Drivers/CMSIS/Include -O0 -ffunction-sections -fdata-sections -Wall -fstack-usage -fcyclomatic-complexity -MMD -MP -MF"$(@:%.o=%.d)" -MT"$@" --specs=nano.specs -mfpu=fpv4-sp-d16 -mfloat-abi=hard -mthumb -o "$@"

clean: clean-Core-2f-Src

clean-Core-2f-Src:
	-$(RM) ./Core/Src/AD983x.cyclo ./Core/Src/AD983x.d ./Core/Src/AD983x.o ./Core/Src/AD983x.su ./Core/Src/FFT.cyclo ./Core/Src/FFT.d ./Core/Src/FFT.o ./Core/Src/FFT.su ./Core/Src/GenFunciones.cyclo ./Core/Src/GenFunciones.d ./Core/Src/GenFunciones.o ./Core/Src/GenFunciones.su ./Core/Src/MCP4725Ax.cyclo ./Core/Src/MCP4725Ax.d ./Core/Src/MCP4725Ax.o ./Core/Src/MCP4725Ax.su ./Core/Src/MCP9808.cyclo ./Core/Src/MCP9808.d ./Core/Src/MCP9808.o ./Core/Src/MCP9808.su ./Core/Src/activeobject.cyclo ./Core/Src/activeobject.d ./Core/Src/activeobject.o ./Core/Src/activeobject.su ./Core/Src/codeprofiler.cyclo ./Core/Src/codeprofiler.d ./Core/Src/codeprofiler.o ./Core/Src/codeprofiler.su ./Core/Src/eventqueue.cyclo ./Core/Src/eventqueue.d ./Core/Src/eventqueue.o ./Core/Src/eventqueue.su ./Core/Src/holdingregobservers.cyclo ./Core/Src/holdingregobservers.d ./Core/Src/holdingregobservers.o ./Core/Src/holdingregobservers.su ./Core/Src/ili9341.cyclo ./Core/Src/ili9341.d ./Core/Src/ili9341.o ./Core/Src/ili9341.su ./Core/Src/ili9341_font.cyclo ./Core/Src/ili9341_font.d ./Core/Src/ili9341_font.o ./Core/Src/ili9341_font.su ./Core/Src/ili9341_gfx.cyclo ./Core/Src/ili9341_gfx.d ./Core/Src/ili9341_gfx.o ./Core/Src/ili9341_gfx.su ./Core/Src/main.cyclo ./Core/Src/main.d ./Core/Src/main.o ./Core/Src/main.su ./Core/Src/rotaryEncoder.cyclo ./Core/Src/rotaryEncoder.d ./Core/Src/rotaryEncoder.o ./Core/Src/rotaryEncoder.su ./Core/Src/statemachine.cyclo ./Core/Src/statemachine.d ./Core/Src/statemachine.o ./Core/Src/statemachine.su ./Core/Src/stm32f4xx_hal_msp.cyclo ./Core/Src/stm32f4xx_hal_msp.d ./Core/Src/stm32f4xx_hal_msp.o ./Core/Src/stm32f4xx_hal_msp.su ./Core/Src/stm32f4xx_it.cyclo ./Core/Src/stm32f4xx_it.d ./Core/Src/stm32f4xx_it.o ./Core/Src/stm32f4xx_it.su ./Core/Src/syscalls.cyclo ./Core/Src/syscalls.d ./Core/Src/syscalls.o ./Core/Src/syscalls.su ./Core/Src/sysmem.cyclo ./Core/Src/sysmem.d ./Core/Src/sysmem.o ./Core/Src/sysmem.su ./Core/Src/system_stm32f4xx.cyclo ./Core/Src/system_stm32f4xx.d ./Core/Src/system_stm32f4xx.o ./Core/Src/system_stm32f4xx.su ./Core/Src/tft_app.cyclo ./Core/Src/tft_app.d ./Core/Src/tft_app.o ./Core/Src/tft_app.su ./Core/Src/tft_image.cyclo ./Core/Src/tft_image.d ./Core/Src/tft_image.o ./Core/Src/tft_image.su ./Core/Src/tft_pantallas.cyclo ./Core/Src/tft_pantallas.d ./Core/Src/tft_pantallas.o ./Core/Src/tft_pantallas.su ./Core/Src/tft_ui.cyclo ./Core/Src/tft_ui.d ./Core/Src/tft_ui.o ./Core/Src/tft_ui.su ./Core/Src/timeevent.cyclo ./Core/Src/timeevent.d ./Core/Src/timeevent.o ./Core/Src/timeevent.su ./Core/Src/utils.cyclo ./Core/Src/utils.d ./Core/Src/utils.o ./Core/Src/utils.su ./Core/Src/w25qxx.cyclo ./Core/Src/w25qxx.d ./Core/Src/w25qxx.o ./Core/Src/w25qxx.su

.PHONY: clean-Core-2f-Src

