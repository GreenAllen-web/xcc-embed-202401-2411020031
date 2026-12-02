/**
  ******************************************************************************
  * @file    tim.c
  * @brief   实验4：TIM6 1 ms 应用节拍 + TIM10_CH1 PWM（10 kHz）
  ******************************************************************************
  */
#include "tim.h"

TIM_HandleTypeDef htim6;
TIM_HandleTypeDef htim10;

/**
  * @brief  TIM6：1 ms 更新中断，作为应用节拍。
  *         84 MHz / (83+1) = 1 MHz；1 MHz / (999+1) = 1 kHz -> 1 ms
  */
void MX_TIM6_Init(void)
{
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  htim6.Instance = TICK_TIM;
  htim6.Init.Prescaler         = 84U - 1U;
  htim6.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim6.Init.Period            = 1000U - 1U;
  htim6.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim6.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim6) != HAL_OK)
  {
    Error_Handler();
  }

  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode     = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim6, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }

  HAL_NVIC_SetPriority(TICK_TIM_IRQn, 2, 0);
  HAL_NVIC_EnableIRQ(TICK_TIM_IRQn);
}

/**
  * @brief  TIM10_CH1：10 kHz PWM，PWM Mode 1 + Low 极性。
  *         168 MHz / (20+1) = 8 MHz；8 MHz / (799+1) = 10 kHz
  *         低电平占空比 = CCR1 / 800
  */
void MX_TIM10_Init(void)
{
  TIM_OC_InitTypeDef sConfigOC = {0};

  htim10.Instance = PWM_TIM;
  htim10.Init.Prescaler         = 20U;
  htim10.Init.CounterMode       = TIM_COUNTERMODE_UP;
  htim10.Init.Period            = PWM_PERIOD - 1U;      /* 799 */
  htim10.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
  htim10.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_PWM_Init(&htim10) != HAL_OK)
  {
    Error_Handler();
  }

  sConfigOC.OCMode     = TIM_OCMODE_PWM1;
  sConfigOC.Pulse      = 0U;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_LOW;            /* 低电平有效 */
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim10, &sConfigOC, PWM_CHANNEL) != HAL_OK)
  {
    Error_Handler();
  }

  /* CCR1 预装载：改比较值时在下一个周期整体生效，避免毛刺 */
  __HAL_TIM_ENABLE_OCxPRELOAD(&htim10, TIM_CHANNEL_1);

  HAL_TIM_MspPostInit(&htim10);
}

/**
  * @brief  定时器时钟使能。
  */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *tim_baseHandle)
{
  if (tim_baseHandle->Instance == TICK_TIM)
  {
    __HAL_RCC_TIM6_CLK_ENABLE();
  }
  else if (tim_baseHandle->Instance == PWM_TIM)
  {
    __HAL_RCC_TIM10_CLK_ENABLE();
  }
}

/**
  * @brief  PWM 输出引脚 PF6 -> TIM10_CH1 (AF3)。
  */

/**
  * @brief  PWM 通道的时钟使能（HAL_TIM_PWM_Init 调用，与 Base 版分开）。
  */
void HAL_TIM_PWM_MspInit(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == PWM_TIM)
  {
    __HAL_RCC_TIM10_CLK_ENABLE();
  }
}

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *timHandle)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (timHandle->Instance == PWM_TIM)
  {
    __HAL_RCC_GPIOF_CLK_ENABLE();

    GPIO_InitStruct.Pin       = PWM_PIN;
    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = PWM_AF;
    HAL_GPIO_Init(PWM_PORT, &GPIO_InitStruct);
  }
}

/**
  * @brief  定时器时钟关闭（HAL_TIM_Base_DeInit 时调用）。
  */
void HAL_TIM_Base_MspDeInit(TIM_HandleTypeDef *tim_baseHandle)
{
  if (tim_baseHandle->Instance == TICK_TIM)
  {
    __HAL_RCC_TIM6_CLK_DISABLE();
    HAL_NVIC_DisableIRQ(TICK_TIM_IRQn);
  }
  else if (tim_baseHandle->Instance == PWM_TIM)
  {
    __HAL_RCC_TIM10_CLK_DISABLE();
    HAL_GPIO_DeInit(PWM_PORT, PWM_PIN);
  }
}
