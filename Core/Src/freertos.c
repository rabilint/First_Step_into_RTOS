/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : freertos.c
  * Description        : Code for freertos applications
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
#include "FreeRTOS.h"
#include "task.h"
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "cmsis_os2.h"
#include "usbd_cdc_if.h"
#include <stdio.h>

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
typedef StaticSemaphore_t osStaticMutexDef_t;
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN Variables */
uint16_t global_distance = 0;
extern TIM_HandleTypeDef htim5;

volatile uint32_t capture_val1 = 0;
volatile uint32_t capture_val2 = 0;
volatile uint8_t is_first_captured = 0;
volatile uint16_t raw_distance = 0;

#define SENSOR_DATA_READY 0x01

/* USER CODE END Variables */
/* Definitions for Data_RC */
osThreadId_t Data_RCHandle;
const osThreadAttr_t Data_RC_attributes = {
  .name = "Data_RC",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal1,
};
/* Definitions for Loger */
osThreadId_t LogerHandle;
const osThreadAttr_t Loger_attributes = {
  .name = "Loger",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for LED_CTRL */
osThreadId_t LED_CTRLHandle;
const osThreadAttr_t LED_CTRL_attributes = {
  .name = "LED_CTRL",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DistanceMutex */
osMutexId_t DistanceMutexHandle;
osStaticMutexDef_t DistanceMutexControlBlock;
const osMutexAttr_t DistanceMutex_attributes = {
  .name = "DistanceMutex",
  .cb_mem = &DistanceMutexControlBlock,
  .cb_size = sizeof(DistanceMutexControlBlock),
};

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN FunctionPrototypes */
void DelayMicroseconds(uint32_t us);
/* USER CODE END FunctionPrototypes */

void StartSensorTask(void *argument);
void StartLoggerTask(void *argument);
void StartLedCtrlTask(void *argument);

extern void MX_USB_DEVICE_Init(void);
void MX_FREERTOS_Init(void); /* (MISRA C 2004 rule 8.1) */

/**
  * @brief  FreeRTOS initialization
  * @param  None
  * @retval None
  */
void MX_FREERTOS_Init(void) {
  /* USER CODE BEGIN Init */

  /* USER CODE END Init */
  /* Create the mutex(es) */
  /* creation of DistanceMutex */
  DistanceMutexHandle = osMutexNew(&DistanceMutex_attributes);

  /* USER CODE BEGIN RTOS_MUTEX */
  /* add mutexes, ... */
  /* USER CODE END RTOS_MUTEX */

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* add semaphores, ... */
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* add queues, ... */
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Data_RC */
  Data_RCHandle = osThreadNew(StartSensorTask, NULL, &Data_RC_attributes);

  /* creation of Loger */
  LogerHandle = osThreadNew(StartLoggerTask, NULL, &Loger_attributes);

  /* creation of LED_CTRL */
  LED_CTRLHandle = osThreadNew(StartLedCtrlTask, NULL, &LED_CTRL_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

}

/* USER CODE BEGIN Header_StartSensorTask */
/**
  * @brief  Function implementing the Data_RC thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartSensorTask */
void StartSensorTask(void *argument)
{
  MX_USB_DEVICE_Init();
  /* init code for USB_DEVICE */
  /* USER CODE BEGIN StartSensorTask */
  /* Infinite loop */
  for(;;)
  {
    osThreadFlagsClear(SENSOR_DATA_READY);

    HAL_GPIO_WritePin(TRIG_PIN_GPIO_Port, TRIG_PIN_Pin, GPIO_PIN_SET);
    DelayMicroseconds(10);
    HAL_GPIO_WritePin(TRIG_PIN_GPIO_Port, TRIG_PIN_Pin, GPIO_PIN_RESET);

    is_first_captured = 0;
    __HAL_TIM_CLEAR_IT(&htim5, TIM_IT_CC1);
    HAL_TIM_IC_Start_IT(&htim5, TIM_CHANNEL_1);

    is_first_captured = 0;
    HAL_TIM_IC_Start_IT(&htim5, TIM_CHANNEL_1);

    uint32_t wait_status = osThreadFlagsWait(SENSOR_DATA_READY, osFlagsWaitAny, 100);

    if (wait_status == SENSOR_DATA_READY)
    {
      if (osMutexAcquire(DistanceMutexHandle, osWaitForever) == osOK)
      {
        global_distance = raw_distance;
        osMutexRelease(DistanceMutexHandle);
      }
    }
    else
    {
      // Таймаут
      HAL_TIM_IC_Stop_IT(&htim5, TIM_CHANNEL_1);
      if (osMutexAcquire(DistanceMutexHandle, osWaitForever) == osOK)
      {
        global_distance = 999;
        osMutexRelease(DistanceMutexHandle);
      }
    }

    osDelay(250);

  }
  /* USER CODE END StartSensorTask */
}

/* USER CODE BEGIN Header_StartLoggerTask */
/**
* @brief Function implementing the Loger thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartLoggerTask */
void StartLoggerTask(void *argument)
{
  char msg[64];
  uint16_t distToPrint = 0;
  /* USER CODE BEGIN StartLoggerTask */
  /* Infinite loop */
  for(;;)
  {
    if (osMutexAcquire(DistanceMutexHandle, osWaitForever) == osOK)
    {
      distToPrint = global_distance;
      osMutexRelease(DistanceMutexHandle);
    }

    int len = snprintf(msg, sizeof(msg), "Distance: %u cm\r\n", distToPrint );

    while (CDC_Transmit_FS((uint8_t*)msg, len) == USBD_BUSY)
    {
      osDelay(1);
    }

    osDelay(1000);
  }
  /* USER CODE END StartLoggerTask */
}

/* USER CODE BEGIN Header_StartLedCtrlTask */
/**
* @brief Function implementing the LED_CTRL thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_StartLedCtrlTask */
void StartLedCtrlTask(void *argument)
{
  uint16_t dist = 0;
  /* USER CODE BEGIN StartLedCtrlTask */
  /* Infinite loop */
  for(;;)
  {
    if (osMutexAcquire(DistanceMutexHandle, osWaitForever) == osOK)
    {
      dist = global_distance;
      osMutexRelease(DistanceMutexHandle);
    }

    if (dist < 30 && dist > 0)
    {
      HAL_GPIO_WritePin(GPIOA, RED_LED_Pin, GPIO_PIN_RESET);
      HAL_GPIO_WritePin(GPIOA, GREEN_LED_Pin, GPIO_PIN_SET);
    } else
    {
      HAL_GPIO_WritePin(GPIOA, GREEN_LED_Pin, GPIO_PIN_RESET);
      HAL_GPIO_WritePin(GPIOA, RED_LED_Pin, GPIO_PIN_SET);
    }
    osDelay(100);
  }
  /* USER CODE END StartLedCtrlTask */
}

/* Private application code --------------------------------------------------*/
/* USER CODE BEGIN Application */
void DelayMicroseconds(uint32_t us) {
  uint32_t iterations = us * 21;
  for (volatile uint32_t i = 0; i < iterations; i++) {}
}
/* USER CODE END Application */

