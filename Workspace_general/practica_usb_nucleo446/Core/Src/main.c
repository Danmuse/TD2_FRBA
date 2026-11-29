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
#include "usb_device.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "usbd_hid.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum {
	STATE_WAIT_INITIAL_RELEASE = 0, // Protección de arranque si B1 inicia presionado
	STATE_IDLE,                     // Esperando pulsación válida
	STATE_DEBOUNCE_PRESS,           // Filtrando rebote al presionar
	STATE_SEND_PRESS,             // Intentando enviar reporte de presión (0x28)
	STATE_HOLD_KEY,                 // Manteniendo tecla presionada por 50 ms
	STATE_SEND_RELEASE,        // Intentando enviar reporte de liberación (0x00)
	STATE_WAIT_RELEASE, // Esperando a que el usuario suelte B1 (evita repetición)
	STATE_DEBOUNCE_RELEASE        // Filtrando rebote al soltar antes de rearmar
} KeyFsmState_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define HID_KEY_ENTER           0x28U   // Usage ID 0x28 (40 decimal) = Return (ENTER)
#define DEBOUNCE_TIME_MS        20U     // Antirrebote mecánico (consigna: ~20 ms)
#define KEY_HOLD_TIME_MS        50U     // Duración del pulso HID antes de liberar (~50 ms)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
UART_HandleTypeDef huart2;

/* USER CODE BEGIN PV */
extern USBD_HandleTypeDef hUsbDeviceFS;

/* Buffer persistente (estático/global) de 8 bytes para evitar corrupción durante la transferencia USB */
static uint8_t hid_report_buffer[8] = { 0 };
static KeyFsmState_t fsm_state = STATE_WAIT_INITIAL_RELEASE;
static uint32_t state_timer = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_USART2_UART_Init(void);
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
  MX_USB_DEVICE_Init();
  /* USER CODE BEGIN 2 */
	/* Verificación inicial al conectar: si B1 ya está presionado, esperar su liberación */
	// if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET) {
	if (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_SET) {
		fsm_state = STATE_WAIT_INITIAL_RELEASE;
	} else {
		fsm_state = STATE_IDLE;
	}
	state_timer = HAL_GetTick();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
	while (1) {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
		uint32_t now = HAL_GetTick();
		GPIO_PinState b1_pressed =
				(HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_SET) ?
						GPIO_PIN_SET : GPIO_PIN_RESET;
		// GPIO_PinState b1_pressed = (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET) ? GPIO_PIN_SET : GPIO_PIN_RESET;

		switch (fsm_state) {
		case STATE_WAIT_INITIAL_RELEASE:
			/* Ensayo E: Si arrancó presionado, no hacer nada hasta que se suelte y estabilice */
			if (b1_pressed == GPIO_PIN_RESET) {
				state_timer = now;
				fsm_state = STATE_DEBOUNCE_RELEASE;
			}
			break;

		case STATE_IDLE:
			/* Esperando flanco de pulsación */
			if (b1_pressed == GPIO_PIN_SET) {
				state_timer = now;
				fsm_state = STATE_DEBOUNCE_PRESS;
			}
			break;

		case STATE_DEBOUNCE_PRESS:
			/* Antirrebote de 20 ms al presionar */
			if (b1_pressed == GPIO_PIN_RESET) {
				/* Fue ruido o rebote corto, volver a reposo */
				fsm_state = STATE_IDLE;
			} else if ((now - state_timer) >= DEBOUNCE_TIME_MS) {
				/* Pulsación confirmada: preparar reporte de Enter presionado */
				hid_report_buffer[0] = 0x00;          // Modificadores (ninguno)
				hid_report_buffer[1] = 0x00;          // Byte reservado OEM
				hid_report_buffer[2] = HID_KEY_ENTER; // Tecla 1: Enter (0x28)
				hid_report_buffer[3] = 0x00;
				hid_report_buffer[4] = 0x00;
				hid_report_buffer[5] = 0x00;
				hid_report_buffer[6] = 0x00;
				hid_report_buffer[7] = 0x00;
				fsm_state = STATE_SEND_PRESS;
			}
			break;

		case STATE_SEND_PRESS:
			/* Solo transmitir si el dispositivo está configurado y el endpoint IN está libre */
			if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
				if (USBD_HID_SendReport(&hUsbDeviceFS, hid_report_buffer, 8)
						== USBD_OK) {
					HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_SET); // Encender LED indicador
					state_timer = now;
					fsm_state = STATE_HOLD_KEY;
				}
				/* Si devuelve USBD_BUSY, permanece en este estado y reintenta en la siguiente vuelta */
			}
			break;

		case STATE_HOLD_KEY:
			/* Esperar 50 ms antes de enviar la liberación (independientemente de si B1 sigue apretado) */
			if ((now - state_timer) >= KEY_HOLD_TIME_MS) {
				hid_report_buffer[2] = 0x00; // Liberar tecla (todas las teclas en 0x00)
				fsm_state = STATE_SEND_RELEASE;
			}
			break;

		case STATE_SEND_RELEASE:
			/* Transmitir reporte de liberación únicamente cuando el endpoint haya terminado el envío anterior */
			if (hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED) {
				if (USBD_HID_SendReport(&hUsbDeviceFS, hid_report_buffer, 8)
						== USBD_OK) {
					HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET); // Apagar LED
					fsm_state = STATE_WAIT_RELEASE;
				}
			}
			break;

		case STATE_WAIT_RELEASE:
			/* Ensayo C: Bloquear nuevas pulsaciones mientras B1 siga presionado */
			if (b1_pressed == GPIO_PIN_RESET) {
				state_timer = now;
				fsm_state = STATE_DEBOUNCE_RELEASE;
			}
			break;

		case STATE_DEBOUNCE_RELEASE:
			/* Antirrebote de 20 ms al soltar antes de rearmar el sistema */
			if (b1_pressed == GPIO_PIN_SET) {
				/* Volvió a rebotar hacia abajo, reiniciar conteo */
				state_timer = now;
			} else if ((now - state_timer) >= DEBOUNCE_TIME_MS) {
				/* Botón completamente estabilizado en reposo: listo para próxima pulsación */
				fsm_state = STATE_IDLE;
			}
			break;

		default:
			fsm_state = STATE_IDLE;
			break;
		}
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
  RCC_OscInitStruct.PLL.PLLQ = 7;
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
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
  GPIO_InitStruct.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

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
	while (1) {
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
