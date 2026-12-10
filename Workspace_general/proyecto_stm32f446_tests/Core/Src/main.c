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
//#include "AD983x.h"
#include "Temp.h"
#include "AD983x.h"
#include <stdio.h>
#include <string.h>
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
I2C_HandleTypeDef hi2c1;

SPI_HandleTypeDef hspi2;

UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */

void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
	tempEXTI_Callback(GPIO_Pin);
}

static AD983x_Handle_t ad9833_dds = {

    .serialDataGpioPort       = GPIOB,
    .serialDataGpioPin        = GPIO_PIN_15,

    .serialClockGpioPort      = GPIOB,
    .serialClockGpioPin       = GPIO_PIN_13,

    .frameSyncGpioPort        = GPIOA,
    .frameSyncGpioPin         = GPIO_PIN_15,

    .spiHandle                = &hspi2,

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

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_SPI2_Init(void);
static void MX_I2C1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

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

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_USART2_UART_Init();
  MX_SPI2_Init();
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */

  tempINIT(&hi2c1, 30, 40, 0);

  /* Initialize: sine 1 kHz — scope should show 1 kHz sine */
  AD983x_Init(&ad9833_dds, AD983X_WAVE_TRIANGLE, 1000u, 0u);
  HAL_Delay(3000);

  uint32_t currentTicks;

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {

	  static uint32_t lastTicks_LED = 0;

	  currentTicks = HAL_GetTick();
	  if (currentTicks - lastTicks_LED >= 500) {
		lastTicks_LED = currentTicks;
		HAL_GPIO_TogglePin(LED_BLINK_GPIO_Port, LED_BLINK_Pin);
	  }



		#if 0
		/* --- Frequency tests (sine waveform) --- */

		/* 10 kHz sine — scope: 10 kHz sine */
		// AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 10000u);
		// HAL_Delay(3000);

		/* 100 kHz sine — scope: 100 kHz sine */
		// AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 100000u);
		// HAL_Delay(3000);

		/* 1 MHz sine — scope: 1 MHz sine */
		// AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000000u);
		// HAL_Delay(3000);

		/* Back to 1 kHz for register switching tests */
		// AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000u);
		// HAL_Delay(3000);

		/* --- FREQ register switching tests --- */

		/* Load 5 kHz into FREQ1 — scope: still 1 kHz (FREQ0 active) */
		// AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_1, 5000u);
		// HAL_Delay(3000);

		/* Switch to FREQ1 — scope: jumps to 5 kHz */
		// AD983x_SelectFreqReg(&ad9833_dds, AD983X_REG_1);
		// HAL_Delay(3000);

		/* Switch back to FREQ0 — scope: returns to 1 kHz */
		// AD983x_SelectFreqReg(&ad9833_dds, AD983X_REG_0);
		// HAL_Delay(3000);

		/* --- Waveform tests (1 kHz) --- */

		/* Triangle — scope: 1 kHz triangle */
		AD983x_SetWaveform(&ad9833_dds, AD983X_WAVE_TRIANGLE);
		HAL_Delay(3000);

		/* Back to 1 kHz for register switching tests */
		AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000u);
		HAL_Delay(3000);

		/* Square — scope: 1 kHz square wave */
		AD983x_SetWaveform(&ad9833_dds, AD983X_WAVE_SQUARE);
		HAL_Delay(3000);

		/* Back to 1 kHz for register switching tests */
		AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000u);
		HAL_Delay(3000);

		/* Sine — scope: 1 kHz sine */
		AD983x_SetWaveform(&ad9833_dds, AD983X_WAVE_SINE);
		HAL_Delay(3000);

		/* Back to 1 kHz for register switching tests */
		AD983x_SetFrequencyHz(&ad9833_dds, AD983X_REG_0, 1000u);
		HAL_Delay(3000);

		/* --- Power tests --- */

		/* Sleep — scope: output freezes at DC (MCLK stopped, DAC holds) */
		AD983x_Sleep(&ad9833_dds);
		HAL_Delay(3000);

		/* Wake — scope: 1 kHz sine resumes */
		// AD983x_Wake(&ad9833_dds);
		// HAL_Delay(3000);

		/* Deep sleep — scope: output drops to 0 V (MCLK + DAC off) */
		AD983x_DeepSleep(&ad9833_dds);
		HAL_Delay(3000);

		/* Wake — scope: 1 kHz sine resumes */
		AD983x_Wake(&ad9833_dds);
		HAL_Delay(3000);

		/* DAC off — scope: output goes to 0 V (DAC off, MCLK still runs) */
		// AD983x_DacOff(&ad9833_dds);
		// HAL_Delay(3000);

		/* Wake — scope: 1 kHz sine resumes */
		// AD983x_Wake(&ad9833_dds);
		// HAL_Delay(3000);

		#endif

		#if 1
		float temperatura;
		char msgstr[64];

		if (tempREAD(&temperatura) == HAL_OK)
		{
		  sprintf(msgstr, "Temperatura: %.2f C\r\n", temperatura);

		  HAL_UART_Transmit(
			  &huart2,
			  (uint8_t *)msgstr,
			  strlen(msgstr),
			  HAL_MAX_DELAY
		  );
		}

		if (tempAlertDetected())
		{
		  HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);

		  HAL_UART_Transmit(&huart2, (uint8_t *)"INTERRUPCION DETECTADA\r\n", 24, HAL_MAX_DELAY);

		  tempCLEARINT();
		}

		HAL_Delay(500);
		#endif
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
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
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE3);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 16;
  RCC_OscInitStruct.PLL.PLLN = 336;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV4;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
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
  hspi2.Init.CLKPolarity = SPI_POLARITY_HIGH;
  hspi2.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi2.Init.NSS = SPI_NSS_SOFT;
  hspi2.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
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

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, LED_BLINK_Pin|LD2_Pin|GPIO_PIN_15, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOB, EN_OPAMP_Pin|GPIO_PIN_12, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : LED_BLINK_Pin LD2_Pin */
  GPIO_InitStruct.Pin = LED_BLINK_Pin|LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pins : EN_OPAMP_Pin PB12 */
  GPIO_InitStruct.Pin = EN_OPAMP_Pin|GPIO_PIN_12;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : TMP_ALERT_Pin */
  GPIO_InitStruct.Pin = TMP_ALERT_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(TMP_ALERT_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PA15 */
  GPIO_InitStruct.Pin = GPIO_PIN_15;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI9_5_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI9_5_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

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
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
