/**
  ******************************************************************************
  * @file    seg.c
  * @brief   6 位共阳数码管动态扫描（TIM7 每 1 ms 调一次 SEG_Scan）
  ******************************************************************************
  */
#include "seg.h"

#define SEG_PORT (*(volatile uint16_t *)0x68000000UL)

/* 共阳段码：dp g f e d c b a，0 = 点亮 */
static const uint8_t kSegCA[10] = {
  0xC0U, 0xF9U, 0xA4U, 0xB0U, 0x99U, 0x92U, 0x82U, 0xF8U, 0x80U, 0x90U
};

static uint8_t s_digits[6] = {0U, 0U, 0U, 0U, 0U, 0U};
static uint8_t s_idx = 0U;

void SEG_SetDigits(const uint8_t *d6)
{
  for (uint8_t i = 0U; i < 6U; i++)
  {
    s_digits[i] = (d6[i] > 9U) ? 0U : d6[i];
  }
}

void SEG_SetTime(uint8_t hour, uint8_t minute, uint8_t second)
{
  uint8_t d[6];
  d[0] = (uint8_t)(hour / 10U);
  d[1] = (uint8_t)(hour % 10U);
  d[2] = (uint8_t)(minute / 10U);
  d[3] = (uint8_t)(minute % 10U);
  d[4] = (uint8_t)(second / 10U);
  d[5] = (uint8_t)(second % 10U);
  SEG_SetDigits(d);
}

/**
  * @brief  送一位：位选（低有效）+ 段码（共阳，低有效）
  */
void SEG_Scan(void)
{
  uint16_t sel = (uint16_t)(~(1U << s_idx) & 0x3FU);     /* DS6..DS1 */
  uint16_t val = (uint16_t)((sel << 8) | kSegCA[s_digits[s_idx]]);
  SEG_PORT = val;
  s_idx = (uint8_t)((s_idx + 1U) % 6U);
}
