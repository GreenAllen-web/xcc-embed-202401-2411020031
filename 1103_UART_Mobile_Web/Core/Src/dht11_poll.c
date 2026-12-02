/**
  ******************************************************************************
  * @file    dht11_poll.c   （TIM2 计时版，1 µs 分辨率）
  ******************************************************************************
  */
#include "dht11_poll.h"
#include "main.h"
#include "usart.h"
extern UART_HandleTypeDef huart1;

#define DQ_PORT   GPIOC
#define DQ_PIN    GPIO_PIN_13

static void tim2_init(void)
{
  __HAL_RCC_TIM2_CLK_ENABLE();
  TIM2->PSC = 15U;              /* 16 MHz / 16 = 1 MHz，计数 1 µs */
  TIM2->ARR = 0xFFFFFFFFU;
  TIM2->EGR = TIM_EGR_UG;
  TIM2->CR1 = TIM_CR1_CEN;
}

static uint32_t now_us(void)
{
  return TIM2->CNT;
}

static void dq_output_low(void)
{
  GPIO_InitTypeDef g = {0};
  g.Pin = DQ_PIN; g.Mode = GPIO_MODE_OUTPUT_OD; g.Pull = GPIO_PULLUP;
  g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(DQ_PORT, &g);
  HAL_GPIO_WritePin(DQ_PORT, DQ_PIN, GPIO_PIN_RESET);
}

static void dq_input(void)
{
  GPIO_InitTypeDef g = {0};
  g.Pin = DQ_PIN; g.Mode = GPIO_MODE_INPUT; g.Pull = GPIO_PULLUP;
  g.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  HAL_GPIO_Init(DQ_PORT, &g);
}

static uint8_t dq_read(void)
{
  return (HAL_GPIO_ReadPin(DQ_PORT, DQ_PIN) == GPIO_PIN_SET) ? 1U : 0U;
}

void DHT11_Poll_Init(void)
{
  __HAL_RCC_GPIOC_CLK_ENABLE();
  tim2_init();
  dq_input();
}

uint8_t DHT11_Read(uint8_t *humi_int, uint8_t *humi_dec,
                   uint8_t *temp_int, uint8_t *temp_dec)
{
  uint8_t  data[5] = {0, 0, 0, 0, 0};
  uint32_t t0, t1;
  uint32_t d;

  /* 1. 起始：拉低 ≥18 ms */
  dq_output_low();
  HAL_Delay(20U);

  /* 2. 释放总线，等传感器应答 */
  dq_input();

  t0 = now_us();
  while (dq_read())                       /* 等待被拉低 */
  {
    if ((now_us() - t0) > 300U) return 1U;
  }
  t0 = now_us();
  while (!dq_read())                      /* 应答低 80 µs */
  {
    if ((now_us() - t0) > 300U) return 1U;
  }
  t0 = now_us();
  while (dq_read())                       /* 应答高 80 µs */
  {
    if ((now_us() - t0) > 300U) return 1U;
  }

  /* 3. 40 位数据 */
  for (uint8_t i = 0U; i < 40U; i++)
  {
    t0 = now_us();
    while (!dq_read())                    /* 每位先有 50 µs 低 */
    {
      if ((now_us() - t0) > 150U) return 2U;
    }
    t0 = now_us();
    while (dq_read())                     /* 高电平宽度决定 0/1 */
    {
      if ((now_us() - t0) > 200U) return 2U;
    }
    d = now_us() - t0;

    data[i / 8U] <<= 1;
    if (d > 48U) data[i / 8U] |= 1U;
  }

  if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) return 3U;
  if ((data[0] == 0U) && (data[2] == 0U)) return 4U;   /* 全 0：视为无效帧 */

  *humi_int  = data[0];
  *humi_dec  = data[1];
  *temp_int  = data[2];
  *temp_dec  = data[3] & 0x7FU;
  return 0U;
}
