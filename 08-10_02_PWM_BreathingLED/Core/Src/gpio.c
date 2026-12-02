/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   实验4：按键 K1（PE0）配置为下降沿外部中断
  ******************************************************************************
  */
#include "gpio.h"

/**
  * @brief  PE0 上拉输入 + 下降沿 EXTI；PF6 的复用输出在 tim.c 中配置。
  */
void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOE_CLK_ENABLE();

  /* PE0：按键输入，上拉，下降沿触发中断 */
  GPIO_InitStruct.Pin  = KEY_GPIO_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(KEY_GPIO_PORT, &GPIO_InitStruct);

  /* EXTI0 优先级低于 1 ms 节拍 */
  HAL_NVIC_SetPriority(KEY_GPIO_IRQn, 3, 0);
  HAL_NVIC_EnableIRQ(KEY_GPIO_IRQn);

  /* USER CODE BEGIN PE_ROWS */
  /* 行线 PE4~PE6：矩阵模式下用于把某一行拉低，配合 PE0 读键 */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6, GPIO_PIN_SET);
  GPIO_InitStruct.Pin   = GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_6;
  GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull  = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);
  /* USER CODE END PE_ROWS */
}
