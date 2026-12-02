/**
  ******************************************************************************
  * @file    fsmc.c  （LCD 探测版：同时打开 NE3 与 NE4）
  ******************************************************************************
  */
#include "fsmc.h"

SRAM_HandleTypeDef hsram1;   /* NE3 */
SRAM_HandleTypeDef hsram2;   /* NE4 */

static void fs_common(SRAM_HandleTypeDef *h, uint32_t bank)
{
  FSMC_NORSRAM_TimingTypeDef Timing = {0};

  h->Instance = FSMC_NORSRAM_DEVICE;
  h->Extended = FSMC_NORSRAM_EXTENDED_DEVICE;

  h->Init.NSBank             = bank;
  h->Init.DataAddressMux     = FSMC_DATA_ADDRESS_MUX_DISABLE;
  h->Init.MemoryType         = FSMC_MEMORY_TYPE_SRAM;
  h->Init.MemoryDataWidth    = FSMC_NORSRAM_MEM_BUS_WIDTH_16;
  h->Init.BurstAccessMode    = FSMC_BURST_ACCESS_MODE_DISABLE;
  h->Init.WaitSignalPolarity = FSMC_WAIT_SIGNAL_POLARITY_LOW;
  h->Init.WrapMode           = FSMC_WRAP_MODE_DISABLE;
  h->Init.WaitSignalActive   = FSMC_WAIT_TIMING_BEFORE_WS;
  h->Init.WriteOperation     = FSMC_WRITE_OPERATION_ENABLE;
  h->Init.WaitSignal         = FSMC_WAIT_SIGNAL_DISABLE;
  h->Init.ExtendedMode       = FSMC_EXTENDED_MODE_DISABLE;
  h->Init.AsynchronousWait   = FSMC_ASYNCHRONOUS_WAIT_DISABLE;
  h->Init.WriteBurst         = FSMC_WRITE_BURST_DISABLE;
  h->Init.PageSize           = FSMC_PAGE_SIZE_NONE;

  Timing.AddressSetupTime      = 3;
  Timing.AddressHoldTime       = 1;
  Timing.DataSetupTime         = 12;
  Timing.BusTurnAroundDuration = 0;
  Timing.CLKDivision           = 2;
  Timing.DataLatency           = 2;
  Timing.AccessMode            = FSMC_ACCESS_MODE_A;

  if (HAL_SRAM_Init(h, &Timing, NULL) != HAL_OK)
  {
    Error_Handler();
  }
}

void MX_FSMC_Init(void)
{
  fs_common(&hsram1, FSMC_NORSRAM_BANK3);   /* 0x68000000 */
  fs_common(&hsram2, FSMC_NORSRAM_BANK4);   /* 0x6C000000 */
}

void HAL_SRAM_MspInit(SRAM_HandleTypeDef *sramHandle)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  if (sramHandle->Instance == FSMC_NORSRAM_DEVICE)
  {
    __HAL_RCC_FSMC_CLK_ENABLE();
    __HAL_RCC_GPIOD_CLK_ENABLE();
    __HAL_RCC_GPIOE_CLK_ENABLE();
    __HAL_RCC_GPIOF_CLK_ENABLE();
    __HAL_RCC_GPIOG_CLK_ENABLE();

    GPIO_InitStruct.Mode      = GPIO_MODE_AF_PP;
    GPIO_InitStruct.Pull      = GPIO_NOPULL;
    GPIO_InitStruct.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    GPIO_InitStruct.Alternate = GPIO_AF12_FSMC;

    /* 地址线 A0..A15 */
    GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 |
                          GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_12 | GPIO_PIN_13 |
                          GPIO_PIN_14 | GPIO_PIN_15;
    HAL_GPIO_Init(GPIOF, &GPIO_InitStruct);

    /* A10..A15 + NE3(PG10) + NE4(PG12) */
    GPIO_InitStruct.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 |
                          GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_10 | GPIO_PIN_12;
    HAL_GPIO_Init(GPIOG, &GPIO_InitStruct);

    /* 数据线 D4..D15 + NBL0/NBL1 */
    GPIO_InitStruct.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 |
                          GPIO_PIN_11 | GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 |
                          GPIO_PIN_15 | GPIO_PIN_0 | GPIO_PIN_1;
    HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

    /* D0..D3、D13..D15、NOE、NWE */
    GPIO_InitStruct.Pin = GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 |
                          GPIO_PIN_15 | GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 |
                          GPIO_PIN_5;
    HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);
  }
}
