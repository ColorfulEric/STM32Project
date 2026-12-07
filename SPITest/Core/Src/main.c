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
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_def.h"
#include "stm32f1xx_hal_gpio.h"
#include <stdint.h>
#include <sys/types.h>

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
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */
#define W25Q_CS_PORT GPIOA
#define W25Q_CS_PIN   GPIO_PIN_4
#define LED_STATE_ADDR 0x000000
#define LED_MAGIC      0XA5
static volatile uint8_t g_flashError = 0;
static uint8_t g_flashID[3] = {0};

//低电平选中芯片，高电平取消选中芯片
static void W25Q_CS_Low(void)
{
  HAL_GPIO_WritePin(W25Q_CS_PORT, W25Q_CS_PIN, GPIO_PIN_RESET);
}

static void W25Q_CS_High(void)
{
  HAL_GPIO_WritePin(W25Q_CS_PORT, W25Q_CS_PIN, GPIO_PIN_SET);
}

//读取状态寄存器
static uint8_t W25Q_ReadStatus(void)
{
  uint8_t cmd = 0x05, status = 0;
  W25Q_CS_Low();
  HAL_SPI_Transmit(&hspi1,&cmd,1,100);
  HAL_SPI_Receive(&hspi1,&status,1,100);
  W25Q_CS_High();
  return status;
}

//等待芯片空闲
static void W25Q_WaitBusy(void)
{
  while(W25Q_ReadStatus() & 0X01){}
}

//读取芯片ID
static void W25Q_ReadID(uint8_t *id)
{
  uint8_t cmd = 0x9f;
  W25Q_CS_Low();
  HAL_SPI_Transmit(&hspi1,&cmd,1,100);
  HAL_SPI_Receive(&hspi1,id,3,100);
  W25Q_CS_High();
}

//写使能
static void W25Q_WriteEnable(void)
{
  uint8_t cmd = 0x06;
  W25Q_CS_Low();
  HAL_SPI_Transmit(&hspi1,&cmd,1,100);
  W25Q_CS_High();
}

//擦除扇区
static void W25Q_EraseSector(uint32_t addr)
{
  uint8_t cmd[4];
  cmd[0] = 0x20;
  cmd[1] = (uint8_t)(addr >> 16);
  cmd[2] = (uint8_t)(addr >> 8);
  cmd[3] = (uint8_t)(addr);

  W25Q_WriteEnable();
  W25Q_CS_Low();
  HAL_SPI_Transmit(&hspi1,cmd,4,100);
  W25Q_CS_High();
  W25Q_WaitBusy();
}

//写入一页数据（最大256字节）
static void W25Q_WritePage(uint32_t addr,const uint8_t *data,uint16_t len)
{
  uint8_t cmd[4];
  cmd[0] = 0x02;
  cmd[1] = (uint8_t)(addr >> 16);
  cmd[2] = (uint8_t)(addr >> 8);
  cmd[3] = (uint8_t)(addr);

  W25Q_WriteEnable();
  W25Q_CS_Low();
  HAL_SPI_Transmit(&hspi1,cmd,4,100);
  HAL_SPI_Transmit(&hspi1,(uint8_t *)data,len,100);
  W25Q_CS_High();
  W25Q_WaitBusy();
}

//读取数据
static void W25Q_ReadData(uint32_t addr,uint8_t *data,uint16_t len)
{
  uint8_t cmd[4];
  cmd[0] = 0x03;
  cmd[1] = (uint8_t)(addr >> 16);
  cmd[2] = (uint8_t)(addr >> 8);
  cmd[3] = (uint8_t)(addr);

  W25Q_CS_Low();
  HAL_SPI_Transmit(&hspi1,cmd,4,100);
  HAL_SPI_Receive(&hspi1,data,len,100);
  W25Q_CS_High();
}

//保存LED状态到Flash
static void SaveLEDState(uint8_t ledOn)
{
  uint8_t buf[2];
  buf[0] = LED_MAGIC;
  buf[1] = ledOn ? 1 : 0;

  W25Q_EraseSector(LED_STATE_ADDR);
  W25Q_WritePage(LED_STATE_ADDR, buf, 2);

  uint8_t chk[2] = {0};
  W25Q_ReadData(LED_STATE_ADDR,chk,2);
  if(chk[0] != LED_MAGIC || chk[1] != buf[1])
  {
    g_flashError = 1;
  }
  else {
    g_flashError = 0;
  }
}

//读取LED状态从Flash
static uint8_t LoadLEDState(void)
{
  uint8_t buf[2] = {0};
  W25Q_ReadData(LED_STATE_ADDR,buf,2);

  if(buf[0] == LED_MAGIC && buf[1] <= 1)
  {
    return buf[1];
  }
  return 0;
}

/**
 * @brief 按键扫描（非阻塞消抖）
 * @note  在主循环里每 5~10ms 调用一次，不要用 delay 等它
 * @return 1 = 刚被按下一次；0 = 无事件
 */
static uint8_t Key_Scan(void)
{
    static uint8_t  stable     = GPIO_PIN_SET;  /* 已确认的稳定电平：高=松开 */
    static uint8_t  lastRaw    = GPIO_PIN_SET;  /* 上次采样值 */
    static uint32_t changeTick = 0;             /* 上次变化时刻(ms) */

    uint8_t raw = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_1);   /* 只看一眼，立即返回 */

    /* ① 电平刚变化：可能只是抖动，先记录时刻，不认账 */
    if (raw != lastRaw)
    {
        lastRaw    = raw;
        changeTick = HAL_GetTick();     /* 重新开始计时 */
        return 0;                        /* 立刻返回，不等待 */
    }

    /* ② 电平已经连续 20ms 没变，且和"已确认状态"不同 → 认账 */
    if (raw != stable && (HAL_GetTick() - changeTick) >= 20)
    {
        stable = raw;
        if (stable == GPIO_PIN_RESET)    /* 由"松开"变成"按下"的瞬间 */
        {
            return 1;                     /* 上报一次按下事件 */
        }
    }

    return 0;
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

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_SPI1_Init();
  /* USER CODE BEGIN 2 */
  W25Q_ReadID(g_flashID);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  uint8_t ledState = LoadLEDState();
  if(ledState == 1)
  {
    HAL_GPIO_WritePin(GPIOC,GPIO_PIN_13,GPIO_PIN_RESET);
  }
  else 
  {
    HAL_GPIO_WritePin(GPIOC,GPIO_PIN_13,GPIO_PIN_SET);
  }
  while (1)
  {
    /* USER CODE END WHILE */
    if(Key_Scan())
    {
      ledState = !ledState;
      if (ledState)
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_RESET);
      else
        HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);
    
      SaveLEDState(ledState);
    }
    HAL_Delay(5);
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
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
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
  hspi1.Init.CLKPhase = SPI_PHASE_2EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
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
  __HAL_RCC_GPIOA_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_4, GPIO_PIN_SET);

  /*Configure GPIO pin : PC13 */
  GPIO_InitStruct.Pin = GPIO_PIN_13;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOC, &GPIO_InitStruct);

  /*Configure GPIO pin : PA1 */
  GPIO_InitStruct.Pin = GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PA4 */
  GPIO_InitStruct.Pin = GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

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
