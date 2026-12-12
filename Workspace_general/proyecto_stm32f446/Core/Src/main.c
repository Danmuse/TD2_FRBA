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
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

DAC_HandleTypeDef hdac;

I2C_HandleTypeDef hi2c1;

QSPI_HandleTypeDef hqspi;
DMA_HandleTypeDef hdma_quadspi;

SPI_HandleTypeDef hspi1;
SPI_HandleTypeDef hspi2;
DMA_HandleTypeDef hdma_spi2_tx;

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

// Variables globales para inspeccionar en Live Expressions del debugger (STM32CubeIDE)
volatile W25Qxx_result_t flash_res = W25QXX_OK;
volatile W25QXX_ID_t     flash_id  = INCOMPATIBLE_MODULE;
volatile uint8_t         test_pass = 0;   // 1 = Todas las pruebas OK, 0 = Error
volatile uint8_t         fail_step = 0;   // Indica en qué paso falló (si falla)
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_QUADSPI_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI2_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_DAC_Init(void);
static void MX_SPI1_Init(void);
static void MX_ADC1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define ADC_VREF_VOLTS   3.3f
#define ADC_MAX_COUNTS   4095.0f

float ADC_PA4_sample(void)
{
    uint32_t raw = 0U;

    HAL_ADC_Start(&hadc1);

    if (HAL_ADC_PollForConversion(&hadc1, 10U) == HAL_OK)
    {
        raw = HAL_ADC_GetValue(&hadc1);
    }

    HAL_ADC_Stop(&hadc1);

    return ((float)raw * ADC_VREF_VOLTS) / ADC_MAX_COUNTS;
}

void W25Q64_RunSelfTest(void) {
    test_pass = 0;
    fail_step = 0;

    // -------------------------------------------------------------------------
    // PASO 1: Inicialización y lectura de JEDEC ID (0xEF4017 o 0xEF7017)
    // -------------------------------------------------------------------------
    flash_res = W25Q_Begin(&g_flash);
    flash_id  = W25Q_GetDeviceID(&g_flash);
    if (flash_res != W25QXX_OK || flash_id == INCOMPATIBLE_MODULE) {
        fail_step = 1;
        return;
    }

    // -------------------------------------------------------------------------
    // PASO 2: Prueba de enteros de 32 bits con cruce de frontera de página
    // Usamos la página 0 (sector 0), arrancando en offset 248:
    // Los primeros 2 uint32_t (8 bytes) caen al final de la página 0 (bytes 248..255)
    // y los siguientes 2 uint32_t caen al inicio de la página 1 (bytes 0..7).
    // -------------------------------------------------------------------------
    uint32_t tx_u32[4] = { 0x11223344, 0xAABBCCDD, 0x12345678, 0xDEADBEEF };
    uint32_t rx_u32[4] = { 0 };

    flash_res = W25Q_WriteClean(&g_flash, tx_u32, W25Q_UINT32, sizeof(tx_u32), 248, 0);
    if (flash_res != W25QXX_OK) {
        fail_step = 2;
        return;
    }

    // Lectura estándar (1 línea, 0x03)
    flash_res = W25Q_Read(&g_flash, rx_u32, W25Q_UINT32, sizeof(rx_u32), 248, 0, false);
    if (flash_res != W25QXX_OK || memcmp(tx_u32, rx_u32, sizeof(tx_u32)) != 0) {
        fail_step = 3;
        return;
    }

    // -------------------------------------------------------------------------
    // PASO 3: Prueba de punto flotante (float) y Fast Read Dual Output (0x3B)
    // Usamos la página 16 (inicio del Sector 1) para no pisar el Sector 0.
    // -------------------------------------------------------------------------
    float tx_float[3] = { -12.345f, 3.141592f, 1024.75f };
    float rx_float[3] = { 0.0f };

    flash_res = W25Q_WriteClean(&g_flash, tx_float, W25Q_FLOAT, sizeof(tx_float), 0, 16);
    if (flash_res != W25QXX_OK) {
        fail_step = 4;
        return;
    }

    // Lectura rápida (Dual Output si W25QXX_USE_DUAL_OUTPUT_READ está activo)
    flash_res = W25Q_Read(&g_flash, rx_float, W25Q_FLOAT, sizeof(rx_float), 0, 16, true);
    if (flash_res != W25QXX_OK) {
        fail_step = 5;
        return;
    }

    for (uint8_t i = 0; i < 3; i++) {
        if (fabsf(tx_float[i] - rx_float[i]) > 1e-6f) {
            fail_step = 6;
            return;
        }
    }

    // -------------------------------------------------------------------------
    // PASO 4: Prueba de Power Down (0xB9) y Release Power Down (0xAB)
    // -------------------------------------------------------------------------
    if (W25Q_PowerManagement(&g_flash, false) != W25QXX_OK) {
        fail_step = 7;
        return;
    }
    HAL_Delay(5);

    if (W25Q_PowerManagement(&g_flash, true) != W25QXX_OK) {
        fail_step = 8;
        return;
    }

    // Verificar que tras despertar sigue respondiendo correctamente
    memset(rx_u32, 0, sizeof(rx_u32));
    flash_res = W25Q_Read(&g_flash, rx_u32, W25Q_UINT32, sizeof(rx_u32), 248, 0, true);
    if (flash_res != W25QXX_OK || memcmp(tx_u32, rx_u32, sizeof(tx_u32)) != 0) {
        fail_step = 9;
        return;
    }

    // -------------------------------------------------------------------------
    // PASO 5: Limpieza opcional (borrado del Sector 0 y Sector 1)
    // -------------------------------------------------------------------------
    if (W25Q_Erase(&g_flash, 0, W25Q_SECTOR_4K_BYTES) != W25QXX_OK ||
        W25Q_Erase(&g_flash, 1, W25Q_SECTOR_4K_BYTES) != W25QXX_OK) {
        fail_step = 10;
        return;
    }

    test_pass = 1; // Éxito total
}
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
  MX_DAC_Init();
  MX_SPI1_Init();
  MX_ADC1_Init();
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
  /*
  uint8_t direccion_7bit_detectada = 0;

  for (uint8_t addr = 0x08; addr < 0x60; addr++)
  {
      if (HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(addr << 1), 2, 10) == HAL_OK)
      {
          direccion_7bit_detectada = addr;
          break;
      }
  }
  */

#ifndef PRUEBAS_NUCLEO   /* la Nucleo no tiene MCP9808 ni AD9833 */
  tempINIT(&hi2c1, 60, 90, 10);

  initMCP(&hi2c1);
  setVoltage(analogMCPA0_agnd, 0, false);
  setVoltage(analogMCPA0_avdd, 0, false);

  /* Initialize: sine 1 kHz — scope should show 1 kHz sine */
  AD983x_Init(&ad9833_dds, AD983X_WAVE_SINE, 100, 0);
  AD983x_DeepSleep(&ad9833_dds);

  // --- APPLICATION ---
  // AD983x_Wake(&ad9833_dds); // Bug fixed
  // AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000);
  // AD983x_SetWaveform(&ad9833_dds, AD983X_WAVE_SQUARE);
  // AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000);
  // -------------------
#else
  (void)ad9833_dds;
#endif

  app_iniciar();   /* LCD, interfaz (splash) y modulos: ver app.h */
  HAL_GPIO_WritePin(LED_TFT_AUX_GPIO_Port, LED_TFT_AUX_Pin, GPIO_PIN_SET);

  RotaryEncoder_Init(&g_encoder);

  // W25Q_Begin(&g_flash);

  uint32_t currentTicks;
  float temp = 0.0;
  // HAL_GPIO_WritePin(EN_OPAMP_GPIO_Port, EN_OPAMP_Pin, RESET);
#ifdef PRUEBAS_NUCLEO
  (void)temp;   /* sin MCP9808 no se lee, y el diagnostico muestra el ADC */
#endif
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1) {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	  static uint32_t lastTicks_LED = 0;
#if UI_PANTALLA_DIAGNOSTICO
	  static uint32_t lastTicks_UpdateTFT = 0;
	  static uint32_t lastTicks_ChangeSignal = 0;
	  static bool status_signalGenerator = false;
	  static bool signal_SineOrTriangle = false;
#endif

	  currentTicks = HAL_GetTick();
	  if (currentTicks - lastTicks_LED >= 500) {
		lastTicks_LED = currentTicks;
		HAL_GPIO_TogglePin(LED_STATUS_GPIO_Port, LED_STATUS_Pin);
#ifndef PRUEBAS_NUCLEO   /* la Nucleo no tiene MCP9808 */
		tempREAD(&temp);
		if (HAL_I2C_GetError(&hi2c1) == HAL_I2C_ERROR_NONE) interfaz_temperatura(temp);
#endif
	  }

#if UI_PANTALLA_DIAGNOSTICO
	  /* pantalla de diagnostico de Danmuse en lugar de la interfaz; el
	   * pulsador prende y apaga el generador */
	  if (currentTicks - lastTicks_UpdateTFT >= 20) {
		lastTicks_UpdateTFT = currentTicks;
		tft_app_statistics(ADC_PA4_sample()/*temp*/, RotaryEncoder_GetPosition(&g_encoder));
	  }

	  if (currentTicks - lastTicks_ChangeSignal >= 8000 && status_signalGenerator) {
		lastTicks_ChangeSignal = currentTicks;
		signal_SineOrTriangle = !signal_SineOrTriangle;
		if (signal_SineOrTriangle) {
			AD983x_SetWaveform(&ad9833_dds, AD983X_WAVE_SINE);
			// AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000);
		} else {
			AD983x_SetWaveform(&ad9833_dds, AD983X_WAVE_TRIANGLE);
			// AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000);
		}

	  }

	  // RotaryEncoder_ButtonPressed(&g_encoder); // Fix to clean the registry after starting
	  if (RotaryEncoder_ButtonPressed(&g_encoder)) {
		  status_signalGenerator = !status_signalGenerator;
		  if (status_signalGenerator) {
			  HAL_GPIO_WritePin(EN_OPAMP_GPIO_Port, EN_OPAMP_Pin, SET);
			  // setVoltage(analogMCPA0_avdd, MCP4725_MAX_VALUE_RESOLUTION / 2, false);
			  // setVoltage(analogMCPA0_agnd, MCP4725_MAX_VALUE_RESOLUTION / 4, false);
			  AD983x_Wake(&ad9833_dds);
			  AD983x_SetWaveform(&ad9833_dds, AD983X_WAVE_SQUARE);
			  AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000);
			  lastTicks_ChangeSignal = currentTicks;
		  } else {
			  AD983x_DeepSleep(&ad9833_dds);
			  // setVoltage(analogMCPA0_avdd, 0, false);
			  // setVoltage(analogMCPA0_agnd, 0, false);
			  HAL_GPIO_WritePin(EN_OPAMP_GPIO_Port, EN_OPAMP_Pin, RESET);
		  }
	  }
#else
	  /* TimeEvent por cada ms y despacho de todos los objetos activos */
	  app_tick();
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
  * @brief DAC Initialization Function
  * @param None
  * @retval None
  */
static void MX_DAC_Init(void)
{

  /* USER CODE BEGIN DAC_Init 0 */

  /* USER CODE END DAC_Init 0 */

  DAC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN DAC_Init 1 */

  /* USER CODE END DAC_Init 1 */

  /** DAC Initialization
  */
  hdac.Instance = DAC;
  if (HAL_DAC_Init(&hdac) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT1 config
  */
  sConfig.DAC_Trigger = DAC_TRIGGER_NONE;
  sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
  if (HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }

  /** DAC channel OUT2 config
  */
  if (HAL_DAC_ConfigChannel(&hdac, &sConfig, DAC_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN DAC_Init 2 */

  /* USER CODE END DAC_Init 2 */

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
