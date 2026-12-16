/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
// #include <stdio.h>
#include <string.h>
#include <math.h>

/* Ajustes de esta maquina, si existe el archivo (no se versiona):
 * PRUEBAS_NUCLEO = se prueba en la NUCLEO-F446RE en vez de la placa */
#if defined(__has_include)
#  if __has_include("config_local.h")
#    include "config_local.h"
#  endif
#endif
#include "app.h"        /* app_iniciar y app_tick: la interfaz y sus modulos */
#include "interfaz.h"   /* interfaz_temperatura */
#include "inductometer.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

/* Parametros fisicos del banco de medicion (ajustar a los valores exactos de tu placa) */
#define C_BANCO_1_F         1.0e-6f     /* Valor en Faradios del capacitor en pins_caps[1] (EXCITE_CAP_INDEX = 1) */
#define R_SERIE_EXC_OHM     50.0f      /* Resistencia serie de excitacion entre salida OPA y nodo LC */
#define VIN_PICO_VOLTS      1.65f      /* Amplitud pico de excitacion (3.3 Vpp / 2 = 1.65 Vp) */
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;
ADC_HandleTypeDef hadc2;
DMA_HandleTypeDef hdma_adc1;

I2C_HandleTypeDef hi2c1;

QSPI_HandleTypeDef hqspi;
DMA_HandleTypeDef hdma_quadspi;

SPI_HandleTypeDef hspi1;
SPI_HandleTypeDef hspi2;
DMA_HandleTypeDef hdma_spi2_tx;

TIM_HandleTypeDef htim2;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
static AD983x_Handle_t ad9833_dds = {
    .serialDataGpioPort       = GPIOB,
    .serialDataGpioPin        = GPIO_PIN_5,
    .serialClockGpioPort      = GPIOB,
    .serialClockGpioPin       = GPIO_PIN_3,
    .frameSyncGpioPort        = GPIOA,
    .frameSyncGpioPin         = GPIO_PIN_15,
    .spiHandle                = &hspi1,
    .masterClockFrequencyHz   = 25000000u,
    .currentWaveformType      = AD983X_WAVE_SINE,
    .activeFrequencyRegister  = AD983X_REG_0,
    .activePhaseRegister      = AD983X_REG_0,
    .sleep1BitState           = AD983X_SLEEP_DISABLED,
    .sleep12BitState          = AD983X_SLEEP_DISABLED,
    .deviceType               = AD983X_DEVICE_AD9833,
    .frequencyHz              = { 0u, 0u },
    .phaseDeg                 = { 0u, 0u }
};

static GPIO_Output_t pin_enable_tft = {LED_TFT_AUX_GPIO_Port, LED_TFT_AUX_Pin};
static GPIO_Output_t pin_enable_gen = {EN_OPAMP_GPIO_Port, EN_OPAMP_Pin};
static GPIO_Output_t pin_enable_opa = {EN_AMP_GPIO_Port, EN_AMP_Pin};
static GPIO_Output_t pins_enable_caps[4] = {
	{EN_FSTCAP_GPIO_Port, EN_FSTCAP_Pin},
	{EN_SNDCAP_GPIO_Port, EN_SNDCAP_Pin},
	{EN_TRDCAP_GPIO_Port, EN_TRDCAP_Pin},
	{EN_FTHCAP_GPIO_Port, EN_FTHCAP_Pin}
};


static volatile bool s_medicion_activa = false;
static uint8_t s_ultimo_prog   = 0xFFu;
static interfaz_med_modo_t s_modo_actual;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_QUADSPI_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI2_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_SPI1_Init(void);
static void MX_ADC1_Init(void);
static void MX_TIM2_Init(void);
static void MX_ADC2_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define ADC_VREF_VOLTS   3.3f
#define ADC_MAX_COUNTS   4095.0f

float ADC_PA4_sample(void)
{
	static float last = 0.0f;

	if(adc_dual_is_active())return last;

	uint32_t raw = 0U;

	HAL_ADC_Start(&hadc1);

    if (HAL_ADC_PollForConversion(&hadc1, 10U) == HAL_OK)
    {
        raw = HAL_ADC_GetValue(&hadc1);
    }

    HAL_ADC_Stop(&hadc1);

    return ((float)raw * ADC_VREF_VOLTS) / ADC_MAX_COUNTS;
}

void procesar_medicion_real(void) {
	if (!s_medicion_activa)
		return;

	Excite_Status_t ex = exciteLC(&ad9833_dds, pin_enable_gen, pin_enable_opa, pins_enable_caps, sizeof(pins_enable_caps) / sizeof(pins_enable_caps[0]));

	if (ex == EXCITE_RUNNING)
	{
		uint8_t prog = lc_sweep_progress_percent();
		if (prog != s_ultimo_prog)
		{
			s_ultimo_prog = prog;
			interfaz_med_progreso(prog);
		}
		return;
	}

	s_medicion_activa = false;

	if (ex == EXCITE_OK)
	{
		LcSweepResult_t r;
		if (exciteLC_GetResult(&r) && r.valid && (r.f0_hz > 0.0f))
		{
			float w0     = 2.0f * (float)M_PI * r.f0_hz;
			float l_h    = 1.0f / (w0 * w0 * C_BANCO_1_F);
			float xl_ohm = w0 * l_h;

			/* Divisor resistivo en resonancia: Vres / Vin = Rs / (R_serie + Rs) */
			float v_res  = r.amp_volts;
			float rs_ohm = (VIN_PICO_VOLTS > v_res)
						 ? (R_SERIE_EXC_OHM * v_res / (VIN_PICO_VOLTS - v_res))
						 : 0.01f;
			if (rs_ohm < 0.01f) rs_ohm = 0.01f;

			float q_val  = xl_ohm / rs_ohm;

			interfaz_med_resultado_t ui_res = {
				.l_h    = l_h,
				.q      = q_val,
				.rs_ohm = rs_ohm,
				.f0_hz  = r.f0_hz,
				.c_f    = C_BANCO_1_F,
				.xl_ohm = xl_ohm
			};

			interfaz_med_resultado(&ui_res);
		}
		else
		{
			/* Barrido completado sin contraste suficiente en el valle */
			interfaz_med_error(INTERFAZ_MED_SIN_INDUCTOR);
		}
	}
	else
	{
		/* Fallo de hardware (EXCITE_ERROR_DAC, EXCITE_ERROR_WAVING, EXCITE_ERROR_ADC, etc.) */
		interfaz_med_error(INTERFAZ_MED_FUERA_DE_RANGO);
	}
}

// 1. Callback llamado por la UI al pulsar PRESS TO MEASURE
static bool mi_medicion_iniciar(interfaz_med_modo_t modo) {
    s_modo_actual = modo;
    s_medicion_activa = true;
    s_ultimo_prog   = 0xFFu;
	// inductometer_on = true;

    /* Si el barrido es rapido y bloqueante, se puede ejecutar aca mismo
       o simplemente levantar la bandera s_medicion_activa para procesarlo
       en el while(1) de main.c sin bloquear la cola de eventos de la UI. */
    return true;
}

// 2. Callback llamado por la UI si vence INTERFAZ_MED_TIMEOUT_MS
static void mi_medicion_detener(void)
{
    s_medicion_activa = false;
    exciteLC_Abort();
}

static const interfaz_med_ops_t k_mis_med_ops = {
    .iniciar = mi_medicion_iniciar,
    .detener = mi_medicion_detener,
};

/* 3. Callback del generador de senales conectado a GenFunctions.c */
static AD983x_Waveform_t map_forma_gen(interfaz_gen_forma_t f)
{
    switch (f) {
        case INTERFAZ_GEN_CUADRADA:   return AD983X_WAVE_SQUARE;
        case INTERFAZ_GEN_TRIANGULAR: return AD983X_WAVE_TRIANGLE;
        case INTERFAZ_GEN_SENO:
        default:                      return AD983X_WAVE_SINE;
    }
}

static bool mi_gen_encender(const interfaz_gen_config_t *cfg)
{
    if (NULL == cfg) return false;
    return generarFuncion(&ad9833_dds, cfg->amplitud_mvpp, cfg->offset_mv, map_forma_gen(cfg->forma), cfg->frecuencia_hz, pin_enable_gen);
}

static bool mi_gen_apagar(void)
{
    apagarFuncion(&ad9833_dds, pin_enable_gen);
    return true;
}

static bool mi_gen_aplicar(const interfaz_gen_config_t *cfg)
{
    if (!interfaz_gen_encendido()) return true;
    return mi_gen_encender(cfg);
}

static const interfaz_gen_ops_t k_mis_gen_ops = {
    .encender = mi_gen_encender,
    .apagar   = mi_gen_apagar,
    .aplicar  = mi_gen_aplicar,
};
/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */
#ifdef PRUEBAS_NUCLEO
  /* NUCLEO-F446RE: no tiene cristal HSE; recibe 8 MHz del MCO del ST-LINK,
   * lo que exige modo bypass. HSEBYP solo se puede escribir con el HSE
   * apagado (estado de reset) y HAL_RCC_OscConfig no lo borra. */
  SET_BIT(RCC->CR, RCC_CR_HSEBYP);
#endif
  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_QUADSPI_Init();
  MX_I2C1_Init();
  MX_SPI2_Init();
  MX_USART2_UART_Init();
  MX_SPI1_Init();
  MX_ADC1_Init();
  MX_TIM2_Init();
  MX_ADC2_Init();
  /* USER CODE BEGIN 2 */
#ifdef PRUEBAS_NUCLEO
  /* NUCLEO: PA9 (TMP_ALERT) queda al aire (no estan el MCP9808 ni R53) y,
   * con EXTI, generaria interrupciones espurias: pull-up interno. En la
   * placa NO: R53 lo lleva a +5 V y el pull interno tiene que seguir
   * apagado. */
  {
    GPIO_InitTypeDef gpio_pa9 = {0};
    gpio_pa9.Pin  = TMP_ALERT_Pin;
    gpio_pa9.Mode = GPIO_MODE_IT_FALLING;
    gpio_pa9.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(TMP_ALERT_GPIO_Port, &gpio_pa9);
    __HAL_GPIO_EXTI_CLEAR_IT(TMP_ALERT_Pin);
  }
#endif

#ifndef PRUEBAS_NUCLEO   /* la Nucleo no tiene MCP9808 ni AD9833 */
  tempINIT(&hi2c1, 60, 90, 10);

  initMCP(&hi2c1);
  setVoltage(analogMCPA0_agnd, 0, false);
  setVoltage(analogMCPA0_avdd, 0, false);

  /* Initialize: sine 1 kHz — scope should show 1 kHz sine */
  AD983x_Init(&ad9833_dds, AD983X_WAVE_SINE, 100, 0);
  while (AD983x_DeepSleep(&ad9833_dds) != AD983X_STATUS_OK && ADC_PA4_sample() > 0) {
	  // Como buena practica, se prohibe continuar en caso de que
	  // la salida del generador de funciones no sea nula.
  }

#else
  (void)ad9833_dds;
#endif

  app_iniciar(); // LCD, interfaz y modulos (app.h)
  interfaz_registrar_medicion(&k_mis_med_ops);

  HAL_GPIO_WritePin(pin_enable_tft.GPIOx, pin_enable_tft.GPIO_Pin, GPIO_PIN_SET);
  HAL_GPIO_WritePin(pin_enable_gen.GPIOx, pin_enable_gen.GPIO_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(pin_enable_opa.GPIOx, pin_enable_opa.GPIO_Pin, GPIO_PIN_RESET);
  for (uint16_t i = 0; i < sizeof(pins_enable_caps) / sizeof(pins_enable_caps[0]); i++) {
	HAL_GPIO_WritePin(pins_enable_caps[i].GPIOx, pins_enable_caps[i].GPIO_Pin, GPIO_PIN_RESET);
  }

  RotaryEncoder_Init(&g_encoder);

  // exciteLC(&ad9833_dds, pin_enable_gen, pin_enable_opa, pins_enable_caps, sizeof(pins_enable_caps) / sizeof(pins_enable_caps[0]));

  uint32_t currentTicks;
  float temp = 0.0;
  interfaz_gen_config_t cfg_dds;
  bool dds_status = false;

  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;		// DEBUG
  DWT->CYCCNT = 0;
  DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;

  generarFuncion(&ad9833_dds, 600, 0, AD983X_WAVE_SINE, 10000, pin_enable_gen);
  HAL_GPIO_WritePin(pin_enable_opa.GPIOx, pin_enable_opa.GPIO_Pin, GPIO_PIN_SET);           /* EN_AMP */
  HAL_GPIO_WritePin(pins_enable_caps[1].GPIOx, pins_enable_caps[1].GPIO_Pin, GPIO_PIN_SET); /* 1 µF */
  HAL_Delay(50);
  adc_dual_enter();
  	  	  	  	  	  	  	  	  	  	  	  	  	  	// DEBUG

#ifdef PRUEBAS_NUCLEO
  (void)temp;   /* sin MCP9808 no se lee, y el diagnostico muestra el ADC */
#endif
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1) {
	  static uint32_t lastTicks_LED = 0;

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  currentTicks = HAL_GetTick();
	  if (currentTicks - lastTicks_LED >= 500) {
		lastTicks_LED = currentTicks;
		// HAL_GPIO_TogglePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin);
#ifndef PRUEBAS_NUCLEO   /* la Nucleo no tiene MCP9808 */
		tempREAD(&temp);
		if (HAL_I2C_GetError(&hi2c1) == HAL_I2C_ERROR_NONE) interfaz_temperatura(temp);
#endif
	  }
#if UI_PANTALLA_DIAGNOSTICO
#else
	  /* TimeEvent por cada ms y despacho de todos los objetos activos */
	  app_tick();
	  //procesar_medicion_real();
	  //interfaz_gen_config(&cfg_dds);
	  if (interfaz_gen_encendido() && !dds_status) {
		  dds_status = true;
		  generarFuncion(&ad9833_dds, cfg_dds.amplitud_mvpp, cfg_dds.offset_mv, (AD983x_Waveform_t)(cfg_dds.forma), cfg_dds.frecuencia_hz, pin_enable_gen);
	  } else if (!interfaz_gen_encendido() && dds_status) {
		  dds_status = false;
		  apagarFuncion(&ad9833_dds, pin_enable_gen);
	  }

	  // DEBUG
	  volatile uint32_t dbg_iguales, dbg_solapadas, dbg_mitades;
	  volatile uint16_t dbg_min, dbg_max;

	  const uint32_t *w;
	  if (adc_dual_acquire(&w)) {
	      uint32_t ig = 0, so = 0; uint16_t mn = 4095, mx = 0;
	      for (uint32_t i = 0; i < ADC_DUAL_HALF_WORDS; i++) {
	          uint16_t a = w[i] & 0xFFFF, b = w[i] >> 16;
	          if (a < mn) mn = a;  if (b < mn) mn = b;
	          if (a > mx) mx = a;  if (b > mx) mx = b;
	          if (i + 1 < ADC_DUAL_HALF_WORDS) {
	              if (w[i] == w[i + 1])                 ig++;
	              if ((w[i] >> 16) == (w[i + 1] >> 16)) so++;
	          }
	      }
	      dbg_iguales = ig; dbg_solapadas = so; dbg_min = mn; dbg_max = mx; dbg_mitades++;
	      adc_dual_release();
	  // DEBUG
#endif
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 8;
  RCC_OscInitStruct.PLL.PLLN = 360;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Activate the Over-Drive mode
  */
  if (HAL_PWREx_EnableOverDrive() != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc1.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_4;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_84CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief ADC2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC2_Init(void)
{

  /* USER CODE BEGIN ADC2_Init 0 */

  /* USER CODE END ADC2_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC2_Init 1 */

  /* USER CODE END ADC2_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc2.Instance = ADC2;
  hadc2.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc2.Init.Resolution = ADC_RESOLUTION_12B;
  hadc2.Init.ScanConvMode = DISABLE;
  hadc2.Init.ContinuousConvMode = DISABLE;
  hadc2.Init.DiscontinuousConvMode = DISABLE;
  hadc2.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc2.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc2.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc2.Init.NbrOfConversion = 1;
  hadc2.Init.DMAContinuousRequests = DISABLE;
  hadc2.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  if (HAL_ADC_Init(&hadc2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_5;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_15CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc2, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC2_Init 2 */

  /* USER CODE END ADC2_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief QUADSPI Initialization Function
  * @param None
  * @retval None
  */
static void MX_QUADSPI_Init(void)
{

  /* USER CODE BEGIN QUADSPI_Init 0 */

  /* USER CODE END QUADSPI_Init 0 */

  /* USER CODE BEGIN QUADSPI_Init 1 */

  /* USER CODE END QUADSPI_Init 1 */
  /* QUADSPI parameter configuration*/
  hqspi.Instance = QUADSPI;
  hqspi.Init.ClockPrescaler = 3;
  hqspi.Init.FifoThreshold = 1;
  hqspi.Init.SampleShifting = QSPI_SAMPLE_SHIFTING_HALFCYCLE;
  hqspi.Init.FlashSize = 23;
  hqspi.Init.ChipSelectHighTime = QSPI_CS_HIGH_TIME_1_CYCLE;
  hqspi.Init.ClockMode = QSPI_CLOCK_MODE_0;
  hqspi.Init.FlashID = QSPI_FLASH_ID_1;
  hqspi.Init.DualFlash = QSPI_DUALFLASH_DISABLE;
  if (HAL_QSPI_Init(&hqspi) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN QUADSPI_Init 2 */

  /* USER CODE END QUADSPI_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_HIGH;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief SPI2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI2_Init(void)
{

  /* USER CODE BEGIN SPI2_Init 0 */

  /* USER CODE END SPI2_Init 0 */

  /* USER CODE BEGIN SPI2_Init 1 */

  /* USER CODE END SPI2_Init 1 */
  /* SPI2 parameter configuration*/
  hspi2.Instance = SPI2;
  hspi2.Init.Mode = SPI_MODE_MASTER;
  hspi2.Init.Direction = SPI_DIRECTION_2LINES;
  hspi2.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi2.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
  hspi2.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi2.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi2.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi2.Init.CRCPolynomial = 10;
  if (HAL_SPI_Init(&hspi2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI2_Init 2 */

  /* USER CODE END SPI2_Init 2 */

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 0;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 119;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA2_CLK_ENABLE();
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream4_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream4_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream4_IRQn);
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);
  /* DMA2_Stream7_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream7_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream7_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, EN_FSTCAP_Pin|EN_SNDCAP_Pin|EN_TRDCAP_Pin|EN_FTHCAP_Pin
                          |DC_TFT_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, LED_STATUS_Pin|LED_TFT_AUX_Pin|CFG_DCDC_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, EN_OPAMP_Pin|EN_AMP_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(CS_TFT_GPIO_Port, CS_TFT_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, RST_TFT_Pin|CS_TOUCH_Pin, GPIO_PIN_SET);

  /*Configure GPIO pin : SW_ENC_Pin */
  GPIO_InitStruct.Pin = SW_ENC_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(SW_ENC_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : DT_ENC_Pin */
  GPIO_InitStruct.Pin = DT_ENC_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(DT_ENC_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : CLK_ENC_Pin */
  GPIO_InitStruct.Pin = CLK_ENC_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(CLK_ENC_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : EN_FSTCAP_Pin EN_SNDCAP_Pin EN_TRDCAP_Pin EN_FTHCAP_Pin
                           RST_TFT_Pin DC_TFT_Pin CS_TOUCH_Pin */
  GPIO_InitStruct.Pin = EN_FSTCAP_Pin|EN_SNDCAP_Pin|EN_TRDCAP_Pin|EN_FTHCAP_Pin
                          |RST_TFT_Pin|DC_TFT_Pin|CS_TOUCH_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : LED_STATUS_Pin LED_TFT_AUX_Pin CFG_DCDC_Pin */
  GPIO_InitStruct.Pin = LED_STATUS_Pin|LED_TFT_AUX_Pin|CFG_DCDC_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : PA6 PA11 PA12 */
  GPIO_InitStruct.Pin = GPIO_PIN_6|GPIO_PIN_11|GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : CH_BT_Pin */
  GPIO_InitStruct.Pin = CH_BT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(CH_BT_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : PC4 PC5 */
  GPIO_InitStruct.Pin = GPIO_PIN_4|GPIO_PIN_5;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pins : PB0 PB7 */
  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_ANALOG;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pins : EN_OPAMP_Pin EN_AMP_Pin */
  GPIO_InitStruct.Pin = EN_OPAMP_Pin|EN_AMP_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : CS_TFT_Pin */
  GPIO_InitStruct.Pin = CS_TFT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(CS_TFT_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : TMP_ALERT_Pin */
  GPIO_InitStruct.Pin = TMP_ALERT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(TMP_ALERT_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : BT_25_Pin BT_75_Pin */
  GPIO_InitStruct.Pin = BT_25_Pin|BT_75_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : BT_50_Pin */
  GPIO_InitStruct.Pin = BT_50_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(BT_50_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : BT_100_Pin */
  GPIO_InitStruct.Pin = BT_100_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(BT_100_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	if (GPIO_Pin == TMP_ALERT_Pin) {
		tempEXTI_Callback();
	}
	if (GPIO_Pin == ENCODER_CLK_PIN) {
		RotaryEncoder_Callback(&g_encoder);
	}
}
/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
	__BKPT(0);
	while (1) { }
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
