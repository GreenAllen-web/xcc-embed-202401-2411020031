/**
  ******************************************************************************
  * @file    gpio.h
  * @brief   GPIO：本实验仅使用 USART1 的 PA9 / PA10（在 usart.c 中配置）
  ******************************************************************************
  */
#ifndef __GPIO_H__
#define __GPIO_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void MX_GPIO_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __GPIO_H__ */
