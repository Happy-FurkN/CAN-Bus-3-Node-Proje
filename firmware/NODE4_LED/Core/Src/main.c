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
#include "can.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MSG_TIMEOUT_MS   500u
#define HAZARD_PERIOD_MS 250u

#define LED1_PIN  GPIO_PIN_0
#define LED2_PIN  GPIO_PIN_1
#define LED3_PIN  GPIO_PIN_2
#define LED4_PIN  GPIO_PIN_3
#define LED_ALL   (LED1_PIN | LED2_PIN | LED3_PIN | LED4_PIN)
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint16_t g_rx_cm         = 999;
volatile uint8_t  g_brake         = 0;
volatile uint32_t g_rx_cm_tick    = 0;
volatile uint32_t g_rx_brake_tick = 0;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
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
  MX_CAN_Init();
  /* USER CODE BEGIN 2 */
  /* CAN filtresi: iki bank — 0x100 (mesafe) + 0x010 (brake) */
  CAN_FilterTypeDef f = {0};
  f.FilterBank           = 0;
  f.FilterMode           = CAN_FILTERMODE_IDMASK;
  f.FilterScale          = CAN_FILTERSCALE_32BIT;
  f.FilterIdHigh         = 0x100 << 5;
  f.FilterIdLow          = 0x0000;
  f.FilterMaskIdHigh     = 0x7FF << 5;
  f.FilterMaskIdLow      = 0x0000;
  f.FilterFIFOAssignment = CAN_RX_FIFO0;
  f.FilterActivation     = ENABLE;
  HAL_CAN_ConfigFilter(&hcan, &f);

  f.FilterBank   = 1;
  f.FilterIdHigh = 0x010 << 5;
  HAL_CAN_ConfigFilter(&hcan, &f);

  HAL_CAN_Start(&hcan);
  HAL_CAN_ActivateNotification(&hcan, CAN_IT_RX_FIFO0_MSG_PENDING);

  HAL_GPIO_WritePin(GPIOA, LED_ALL, GPIO_PIN_RESET);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
	  uint32_t now = HAL_GetTick();
	  uint16_t cm;
	  uint8_t  brake;
	  uint32_t cm_tick, brake_tick;

	  __disable_irq();
	  cm         = g_rx_cm;
	  brake      = g_brake;
	  cm_tick    = g_rx_cm_tick;
	  brake_tick = g_rx_brake_tick;
	  __enable_irq();

	  /* ÖNCELİK 1: Brake basılı → hazard blink */
	  if ((brake_tick != 0) && ((now - brake_tick) <= MSG_TIMEOUT_MS) && (brake == 1))
	  {
	      uint8_t on = ((now / HAZARD_PERIOD_MS) & 1u) == 0u;
	      HAL_GPIO_WritePin(GPIOA, LED_ALL, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
	  }
	  /* ÖNCELİK 2: Mesafe taze → ladder */
	  else if ((cm_tick != 0) && ((now - cm_tick) <= MSG_TIMEOUT_MS))
	  {
	      HAL_GPIO_WritePin(GPIOA, LED1_PIN, (cm <= 40) ? GPIO_PIN_SET : GPIO_PIN_RESET);
	      HAL_GPIO_WritePin(GPIOA, LED2_PIN, (cm <= 30) ? GPIO_PIN_SET : GPIO_PIN_RESET);
	      HAL_GPIO_WritePin(GPIOA, LED3_PIN, (cm <= 20) ? GPIO_PIN_SET : GPIO_PIN_RESET);
	      HAL_GPIO_WritePin(GPIOA, LED4_PIN, (cm <= 10) ? GPIO_PIN_SET : GPIO_PIN_RESET);
	  }
	  /* ÖNCELİK 3: Timeout → hepsi sönük */
	  else
	  {
	      HAL_GPIO_WritePin(GPIOA, LED_ALL, GPIO_PIN_RESET);
	  }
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

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.HSEPredivValue = RCC_HSE_PREDIV_DIV1;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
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

/* USER CODE BEGIN 4 */
void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *hcan_ptr)
{
    CAN_RxHeaderTypeDef hdr;
    uint8_t buf[8];
    if (HAL_CAN_GetRxMessage(hcan_ptr, CAN_RX_FIFO0, &hdr, buf) == HAL_OK)
    {
        if (hdr.StdId == 0x100 && hdr.DLC >= 2)
        {
            g_rx_cm      = ((uint16_t)buf[0] << 8) | buf[1];
            g_rx_cm_tick = HAL_GetTick();
        }
        else if (hdr.StdId == 0x010 && hdr.DLC >= 1)
        {
            g_brake         = buf[0];
            g_rx_brake_tick = HAL_GetTick();
        }
        HAL_GPIO_TogglePin(GPIOC, GPIO_PIN_13);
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
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
