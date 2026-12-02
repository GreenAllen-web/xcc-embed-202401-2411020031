/**
  ******************************************************************************
  * @file    tim.h
  * @brief   实验4：TIM6 1 ms 应用节拍 + TIM10_CH1 PWM（10 kHz）
  ******************************************************************************
  * 时钟条件（与课程工程一致）：
  *   SYSCLK 168 MHz,  APB1 = 42 MHz  -> TIM6  输入 84 MHz
  *                    APB2 = 84 MHz  -> TIM10 输入 168 MHz
  *   TIM6 : PSC = 83, ARR = 999  -> 1 ms 更新中断
  *   TIM10: PSC = 20, ARR = 799  -> 10 kHz PWM, 800 级分辨率
  *   PWM  : PWM Mode 1 + Low 极性（LED 低电平点亮，CCR1 越大越亮）
  ******************************************************************************
  */
#ifndef __TIM_H__
#define __TIM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

/* ---- 应用节拍 ---- */
#define TICK_TIM              TIM6
#define TICK_TIM_IRQn         TIM6_DAC_IRQn

/* ---- PWM 输出：TIM10_CH1 -> PF6 (AF3)，低电平有效 ---- */
#define PWM_TIM               TIM10
#define PWM_CHANNEL           TIM_CHANNEL_1
#define PWM_PERIOD            800U          /* ARR + 1，CCR1 取值范围 0..800 */
#define PWM_PORT              GPIOF
#define PWM_PIN               GPIO_PIN_6
#define PWM_AF                GPIO_AF3_TIM10

extern TIM_HandleTypeDef htim6;
extern TIM_HandleTypeDef htim10;

void MX_TIM6_Init(void);
void MX_TIM10_Init(void);
void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

#ifdef __cplusplus
}
#endif

#endif /* __TIM_H__ */
