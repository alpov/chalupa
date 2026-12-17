/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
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

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32l0xx_ll_adc.h"
#include "stm32l0xx_ll_iwdg.h"
#include "stm32l0xx_ll_lptim.h"
#include "stm32l0xx_ll_crs.h"
#include "stm32l0xx_ll_rcc.h"
#include "stm32l0xx_ll_bus.h"
#include "stm32l0xx_ll_system.h"
#include "stm32l0xx_ll_exti.h"
#include "stm32l0xx_ll_cortex.h"
#include "stm32l0xx_ll_utils.h"
#include "stm32l0xx_ll_pwr.h"
#include "stm32l0xx_ll_dma.h"
#include "stm32l0xx_ll_gpio.h"

#if defined(USE_FULL_ASSERT)
#include "stm32_assert.h"
#endif /* USE_FULL_ASSERT */

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */

/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */

/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);
void MX_ADC_Init(void);

/* USER CODE BEGIN EFP */

/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define RE_OUT1_Pin LL_GPIO_PIN_1
#define RE_OUT1_GPIO_Port GPIOA
#define RE_OUT2_Pin LL_GPIO_PIN_2
#define RE_OUT2_GPIO_Port GPIOA
#define ADC_BAT_Pin LL_GPIO_PIN_3
#define ADC_BAT_GPIO_Port GPIOA
#define DCDC_EN_Pin LL_GPIO_PIN_4
#define DCDC_EN_GPIO_Port GPIOA
#define ADC_INA_Pin LL_GPIO_PIN_5
#define ADC_INA_GPIO_Port GPIOA
#define REF_EN_Pin LL_GPIO_PIN_6
#define REF_EN_GPIO_Port GPIOA
#define ADC_REF_Pin LL_GPIO_PIN_7
#define ADC_REF_GPIO_Port GPIOA
#define DISP_EN_Pin LL_GPIO_PIN_0
#define DISP_EN_GPIO_Port GPIOB
#define DISP_DIO_Pin LL_GPIO_PIN_1
#define DISP_DIO_GPIO_Port GPIOB
#define DISP_CLK_Pin LL_GPIO_PIN_2
#define DISP_CLK_GPIO_Port GPIOB
#define BTN_MINUS_Pin LL_GPIO_PIN_10
#define BTN_MINUS_GPIO_Port GPIOB
#define BTN_MINUS_EXTI_IRQn EXTI4_15_IRQn
#define BTN_PLUS_Pin LL_GPIO_PIN_11
#define BTN_PLUS_GPIO_Port GPIOB
#define BTN_PLUS_EXTI_IRQn EXTI4_15_IRQn
#define LED_OPEN_Pin LL_GPIO_PIN_12
#define LED_OPEN_GPIO_Port GPIOB
#define LED_TX_Pin LL_GPIO_PIN_13
#define LED_TX_GPIO_Port GPIOB
#define RFM_MISO_Pin LL_GPIO_PIN_8
#define RFM_MISO_GPIO_Port GPIOA
#define RFM_INT0_Pin LL_GPIO_PIN_9
#define RFM_INT0_GPIO_Port GPIOA
#define RFM_INT0_EXTI_IRQn EXTI4_15_IRQn
#define RFM_MOSI_Pin LL_GPIO_PIN_10
#define RFM_MOSI_GPIO_Port GPIOA
#define RFM_SCK_Pin LL_GPIO_PIN_11
#define RFM_SCK_GPIO_Port GPIOA
#define RFM_SS_Pin LL_GPIO_PIN_12
#define RFM_SS_GPIO_Port GPIOA
#define BTN_SET_Pin LL_GPIO_PIN_3
#define BTN_SET_GPIO_Port GPIOB
#define BTN_OPEN_Pin LL_GPIO_PIN_4
#define BTN_OPEN_GPIO_Port GPIOB
#define BTN_OPEN_EXTI_IRQn EXTI4_15_IRQn
#define VIN_DET_Pin LL_GPIO_PIN_7
#define VIN_DET_GPIO_Port GPIOB
#ifndef NVIC_PRIORITYGROUP_0
#define NVIC_PRIORITYGROUP_0         ((uint32_t)0x00000007) /*!< 0 bit  for pre-emption priority,
                                                                 4 bits for subpriority */
#define NVIC_PRIORITYGROUP_1         ((uint32_t)0x00000006) /*!< 1 bit  for pre-emption priority,
                                                                 3 bits for subpriority */
#define NVIC_PRIORITYGROUP_2         ((uint32_t)0x00000005) /*!< 2 bits for pre-emption priority,
                                                                 2 bits for subpriority */
#define NVIC_PRIORITYGROUP_3         ((uint32_t)0x00000004) /*!< 3 bits for pre-emption priority,
                                                                 1 bit  for subpriority */
#define NVIC_PRIORITYGROUP_4         ((uint32_t)0x00000003) /*!< 4 bits for pre-emption priority,
                                                                 0 bit  for subpriority */
#endif

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
