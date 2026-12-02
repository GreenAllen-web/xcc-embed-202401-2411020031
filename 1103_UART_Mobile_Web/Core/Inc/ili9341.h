/**
  ******************************************************************************
  * @file    ili9341.h
  * @brief   Minimal ILI9341 (240x320, 16-bit parallel) driver for the
  *          STM32F407 FSMC LCD interface.
  ******************************************************************************
  * The controller is accessed as an 8080-style parallel bus through FSMC:
  * the command register and the data register occupy two different addresses
  * of the NOR/SRAM bank that drives the panel (NE4 here), so each access is
  * a plain half-word store, no GPIO bit-banging.
  ******************************************************************************
  */
#ifndef __ILI9341_H__
#define __ILI9341_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/* Panel geometry (ILI9341 native, portrait). */
#define ILI9341_WIDTH   320U
#define ILI9341_HEIGHT  240U

/* 16-bit RGB565 colours used by the demo code. */
#define WHITE   0xFFFFU
#define BLACK   0x0000U
#define BLUE    0x001FU
#define RED     0xF800U
#define GREEN   0x07E0U
#define CYAN    0x7FFFU
#define YELLOW  0xFFE0U
#define GRAY    0x8430U

void     ILI9341_Init(void);
void     ILI9341_Clear(uint16_t color);
void     ILI9341_DrawPoint(uint16_t x, uint16_t y, uint16_t color);
void     ILI9341_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1,
                      uint16_t color);
void     ILI9341_ShowChar(uint16_t x, uint16_t y, char ch,
                          uint8_t size, uint16_t fc, uint16_t bg);
void     ILI9341_ShowString(uint16_t x, uint16_t y, const char *str,
                            uint8_t size, uint16_t fc, uint16_t bg);
uint16_t ILI9341_ReadID(void);

#ifdef __cplusplus
}
#endif

#endif /* __ILI9341_H__ */
