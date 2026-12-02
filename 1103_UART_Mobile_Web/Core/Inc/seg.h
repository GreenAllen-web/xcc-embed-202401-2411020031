/**
  ******************************************************************************
  * @file    seg.h
  * @brief   6 位共阳数码管（FSMC NE3 + 两片 74HC573 锁存）
  ******************************************************************************
  * 第07章：数码管挂 FSMC Bank1.Sector3（NE3，0x68000000），
  *         FSMC_D[7:0]  = 段选 dp,g,f,e,d,c,b,a（共阳，低电平点亮）
  *         FSMC_D[13:8] = 位选 DS6..DS1（低电平选中）
  ******************************************************************************
  */
#ifndef __SEG_H__
#define __SEG_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

void SEG_SetTime(uint8_t hour, uint8_t minute, uint8_t second);
void SEG_SetDigits(const uint8_t *d6);
void SEG_Scan(void);

#ifdef __cplusplus
}
#endif

#endif /* __SEG_H__ */
