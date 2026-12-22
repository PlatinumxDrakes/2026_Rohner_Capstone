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

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/

/* Button state */
#define BUTTON_RELEASED                    0U
#define BUTTON_PRESSED                     1U
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

__IO uint32_t BspButtonState = BUTTON_RELEASED;
I2C_HandleTypeDef hi2c1;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_I2C1_Init(void);
/* USER CODE BEGIN PFP */
static void DFR0555_Init(void);
static void DFR0555_PrintLine(uint8_t row, const char *text);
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
  MX_I2C1_Init();
  /* USER CODE BEGIN 2 */
  DFR0555_Init();
  /* USER CODE END 2 */

  /* Initialize leds */
  BSP_LED_Init(LED2);

  /* Initialize USER push-button, will be used to trigger an interrupt each time it's pressed.*/
  BSP_PB_Init(BUTTON_USER, BUTTON_MODE_EXTI);

  /* USER CODE BEGIN BSP */

  /* -- Sample board code to switch on leds ---- */
  BSP_LED_On(LED2);

  /* USER CODE END BSP */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {

    /* -- Sample board code for User push-button in interrupt mode ---- */
    if (BspButtonState == BUTTON_PRESSED)
    {
      /* Update button state */
      BspButtonState = BUTTON_RELEASED;
      /* -- Sample board code to toggle leds ---- */
      BSP_LED_Toggle(LED2);
      /* ..... Perform your action ..... */
    }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
	uint32_t now = HAL_GetTick();

	/* PB12: 2s period (1900ms HIGH, 100ms LOW) */
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, ((now % 2000U) < 1900U) ? GPIO_PIN_SET : GPIO_PIN_RESET);

	/* PC1 check: if LOW, stop PB13 and PB15 (drive both LOW) */
	if (HAL_GPIO_ReadPin(GPIOC, GPIO_PIN_1) == GPIO_PIN_SET)
	{
	  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13 | GPIO_PIN_15, GPIO_PIN_RESET);
	}
	else
	{
	  /* PB13: 20s period, 50% duty (10s HIGH, 10s LOW) */
	  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, ((now % 20000U) < 10000U) ? GPIO_PIN_SET : GPIO_PIN_RESET);

	  /* PB15: 10s period, 20% duty (2s HIGH, 8s LOW) */
	  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, ((now % 10000U) < 2000U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
	}

	/* DFR0555: cycle 2-line messages every 2 seconds */
	static const char *const messages[] = {
	  "hi camwin",
	  "hi brycen",
	  "hi alex",
	  "hi brian",
	  "hello world"
	};
	static uint32_t lastLcdIdx = 0xFFFFFFFFU;
	uint32_t lcdIdx = (now / 2000U) % 5U;
	if (lcdIdx != lastLcdIdx)
	{
	  lastLcdIdx = lcdIdx;
	  DFR0555_PrintLine(0, messages[lcdIdx]);
	  DFR0555_PrintLine(1, messages[(lcdIdx + 1U) % 5U]);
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

  /*Configure GPIO pins : USART_TX_Pin USART_RX_Pin */
  GPIO_InitStruct.Pin = USART_TX_Pin|USART_RX_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF7_USART2;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */
    /* Outputs: PB12, PB13, PB15 */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_15, GPIO_PIN_RESET);
    GPIO_InitStruct.Pin = GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_15;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    /* Input: PC1 with internal pull-up */
    GPIO_InitStruct.Pin = GPIO_PIN_1;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);
  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */
#define DFR_LCD_ADDR     (0x3EU << 1)
#define DFR_BL_ADDR_V10  (0x60U << 1)
#define DFR_BL_ADDR_V11  (0x6BU << 1)
#define DFR_BL_ADDR_V20  (0x2DU << 1)

static void DFR0555_WriteReg(uint16_t addr, uint8_t reg, uint8_t val)
{
  uint8_t buf[2] = { reg, val };
  HAL_I2C_Master_Transmit(&hi2c1, addr, buf, 2, 50);
}

static void DFR0555_BacklightInit(void)
{
  if (HAL_I2C_IsDeviceReady(&hi2c1, DFR_BL_ADDR_V10, 2, 20) == HAL_OK)
  {
    DFR0555_WriteReg(DFR_BL_ADDR_V10, 0x00, 0x00);
    DFR0555_WriteReg(DFR_BL_ADDR_V10, 0x08, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V10, 0x01, 0x00);
    DFR0555_WriteReg(DFR_BL_ADDR_V10, 0x04, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V10, 0x03, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V10, 0x02, 0xFF);
  }
  else if (HAL_I2C_IsDeviceReady(&hi2c1, DFR_BL_ADDR_V11, 2, 20) == HAL_OK)
  {
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x2F, 0x00);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x00, 0x20);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x01, 0x00);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x02, 0x00);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x03, 0x00);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x04, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x05, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x06, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x07, 0x00);
    DFR0555_WriteReg(DFR_BL_ADDR_V11, 0x1D, 0x07);
  }
  else if (HAL_I2C_IsDeviceReady(&hi2c1, DFR_BL_ADDR_V20, 2, 20) == HAL_OK)
  {
    DFR0555_WriteReg(DFR_BL_ADDR_V20, 0x01, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V20, 0x02, 0xFF);
    DFR0555_WriteReg(DFR_BL_ADDR_V20, 0x03, 0xFF);
  }
}

static void DFR0555_Init(void)
{
  HAL_Delay(50);
  DFR0555_WriteReg(DFR_LCD_ADDR, 0x80, 0x28); /* 2 lines, 5x8 font */
  HAL_Delay(5);
  DFR0555_WriteReg(DFR_LCD_ADDR, 0x80, 0x28);
  HAL_Delay(1);
  DFR0555_WriteReg(DFR_LCD_ADDR, 0x80, 0x28);
  DFR0555_WriteReg(DFR_LCD_ADDR, 0x80, 0x0C); /* Display ON, cursor OFF */
  DFR0555_WriteReg(DFR_LCD_ADDR, 0x80, 0x01); /* Clear display */
  HAL_Delay(2);
  DFR0555_WriteReg(DFR_LCD_ADDR, 0x80, 0x06); /* Auto-increment cursor */
  DFR0555_BacklightInit();
}

static void DFR0555_PrintLine(uint8_t row, const char *text)
{
  DFR0555_WriteReg(DFR_LCD_ADDR, 0x80, (row == 0U) ? 0x80U : 0xC0U);
  for (uint8_t i = 0; i < 16U; i++)
  {
    uint8_t ch = (*text != '\0') ? (uint8_t)(*text++) : (uint8_t)' ';
    DFR0555_WriteReg(DFR_LCD_ADDR, 0x40, ch);
  }
}
/* USER CODE END 4 */

/**
  * @brief EXTI line detection callbacks
  * @param GPIO_Pin: Specifies the pins connected EXTI line
  * @retval None
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if(GPIO_Pin==USER_BUTTON_PIN)
  {
    BspButtonState = BUTTON_PRESSED;
  }
}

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
