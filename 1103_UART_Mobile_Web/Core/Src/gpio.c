/**
  ******************************************************************************
  * @file    gpio.c
  * @brief   GPIO 时钟使能（USART1 的 PA9/PA10 在 usart.c 中配置为 AF7）
  ******************************************************************************
  */
#include "gpio.h"

void MX_GPIO_Init(void)
{
  /* SWD 调试口 PA13 / PA14 保持默认，不做改动 */
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();

  /* PE0/PE1/PE2：调时/分/秒按键，上拉输入 */
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  GPIO_InitStruct.Pin  = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);
}
