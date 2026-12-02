/**
  ******************************************************************************
  * @file    gpio.h
  * @brief   实验4：按键 K1（PE0）外部中断
  ******************************************************************************
  *   PE0 : K1，上拉输入，按下为低电平，下降沿触发 EXTI0
  *   PF6 : TIM10_CH1 PWM 输出（在 tim.c 的 HAL_TIM_MspPostInit 中配置）
  ******************************************************************************
  */
#ifndef __GPIO_H__
#define __GPIO_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* ---- 按键硬件定义 ---- */
#define KEY_GPIO_PORT      GPIOE
#define KEY_GPIO_PIN       GPIO_PIN_0
#define KEY_GPIO_IRQn      EXTI0_IRQn

void MX_GPIO_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __GPIO_H__ */
