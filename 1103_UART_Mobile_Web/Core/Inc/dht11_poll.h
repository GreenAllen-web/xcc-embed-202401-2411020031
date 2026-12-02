/**
  ******************************************************************************
  * @file    dht11_poll.h
  * @brief   DHT11 轮询式读取（PC13，开漏 + 上拉；DWT 计时）
  ******************************************************************************
  */
#ifndef __DHT11_POLL_H__
#define __DHT11_POLL_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* 返回值：0 = 成功；1 = 无响应；2 = 时序错误；3 = 校验错 */
uint8_t DHT11_Read(uint8_t *humi_int, uint8_t *humi_dec,
                   uint8_t *temp_int, uint8_t *temp_dec);
void    DHT11_Poll_Init(void);

#ifdef __cplusplus
}
#endif

#endif /* __DHT11_POLL_H__ */
