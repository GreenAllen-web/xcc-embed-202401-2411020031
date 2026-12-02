/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   串口校时 + DHT11 温湿度监测 + 六位数码管 + 调时按键
  ******************************************************************************
  *   USART1   PA9/PA10  115200 8N1   —— 七字节校时 + 文本 ACK + ENV/ERR 上行
  *   DHT11    PC13（开漏 + 4.7k 上拉）—— 每 2 s 轮询一次
  *   TFT      2.8" ILI9341，FSMC NE4，RS=A6，横屏 320x240（MADCTL=0x68）
  *   SEG      6 位共阳数码管，FSMC NE3（0x68000000），TIM7 1 kHz 扫描
  *   KEY      PE0/PE1/PE2 = 调时 / 调分 / 调秒
  *   TIM6     1 Hz 软件时钟
  ******************************************************************************
  */
/* USER CODE END Header */
#include "main.h"
#include "usart.h"
#include "gpio.h"
#include "tim.h"
#include "fsmc.h"
#include "ili9341.h"
#include "dht11_poll.h"
#include "seg.h"

#define RX_BUF_SIZE 128U

void SystemClock_Config(void);
void Error_Handler(void);

/* 年(0-99 -> 2000-2099)、月、日、星期(1-7)、时、分、秒 */
static uint8_t dt[7] = {26U, 11U, 28U, 6U, 10U, 10U, 45U};
static uint16_t ack = 0U;      /* 逐字节累计应答计数（模 256 输出） */
static uint8_t packet[7];
static uint8_t pos = 0U;
static uint16_t env_seq = 0U;  /* 采集序号，每次测量 +1 */

static uint8_t humi_i = 0U, humi_d = 0U, temp_i = 0U, temp_d = 0U;
static uint8_t dht_state = 1U;

static volatile uint8_t clock_tick = 0U;

static const char *const kWeek[8] = {"", "Monday", "Tuesday", "Wednesday",
                                     "Thursday", "Friday", "Saturday", "Sunday"};

/* ---------------------------------------------------------------- 按键 */
typedef struct
{
  uint16_t pin;
  uint8_t  idle;      /* 上电时的空闲电平 */
  uint8_t  stable;
  uint8_t  last;
  uint32_t t;
} key_t;

static key_t keys[3] = {
  {GPIO_PIN_0, 1U, 1U, 1U, 0U},
  {GPIO_PIN_1, 1U, 1U, 1U, 0U},
  {GPIO_PIN_2, 1U, 1U, 1U, 0U},
};

/* ---------------------------------------------------------------- 显示 */
static void DrawTime(void);
static void DrawDate(void);

static uint8_t DaysInMonth(uint8_t year, uint8_t month)
{
  static const uint8_t d[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if ((month == 2U) && (((year + 2000U) % 4U) == 0U)) return 29U;
  return d[month];
}

static uint8_t PacketValid(const uint8_t *p)
{
  if (p[0] > 99U) return 0U;
  if ((p[1] < 1U) || (p[1] > 12U)) return 0U;
  if ((p[2] < 1U) || (p[2] > DaysInMonth(p[0], p[1]))) return 0U;
  if ((p[3] < 1U) || (p[3] > 7U)) return 0U;
  if (p[4] > 23U) return 0U;
  if (p[5] > 59U) return 0U;
  if (p[6] > 59U) return 0U;
  return 1U;
}

static void Fmt2(char *s, uint8_t v)
{
  s[0] = (char)('0' + v / 10U);
  s[1] = (char)('0' + v % 10U);
}

static void DrawLayout(void)
{
  ILI9341_Clear(WHITE);
  ILI9341_Fill(0U, 110U, ILI9341_WIDTH - 1U, ILI9341_HEIGHT - 1U, BLUE);
  ILI9341_ShowString(56U, 14U, "USART Clock + DHT11 Monitor", 16U, BLACK, WHITE);
  ILI9341_Fill(92U, 40U, 228U, 84U, GREEN);
}

static void DrawTime(void)
{
  char t[9];
  Fmt2(&t[0], dt[4]);
  t[2] = ':';
  Fmt2(&t[3], dt[5]);
  t[5] = ':';
  Fmt2(&t[6], dt[6]);
  t[8] = '\0';
  ILI9341_ShowString(96U, 46U, t, 32U, BLACK, GREEN);
}

static void DrawDate(void)
{
  char d[12];
  Fmt2(&d[0], 20U);
  Fmt2(&d[2], dt[0]);
  d[4] = '-'; Fmt2(&d[5], dt[1]);
  d[7] = '-'; Fmt2(&d[8], dt[2]);
  d[10] = '\0';

  ILI9341_Fill(0U, 90U, ILI9341_WIDTH - 1U, 108U, WHITE);
  ILI9341_ShowString(84U, 92U, d, 16U, BLACK, WHITE);
  ILI9341_ShowString(172U, 92U, kWeek[dt[3]], 16U, BLACK, WHITE);
  ILI9341_ShowString(264U, 92U, "          ", 16U, BLACK, WHITE);
}

static void DrawEnv(void)
{
  char t[24];

  if (dht_state == 0U)
  {
    t[0] = 'T'; t[1] = 'e'; t[2] = 'm'; t[3] = 'p'; t[4] = ':'; t[5] = ' ';
    Fmt2(&t[6], temp_i);
    t[8] = '.'; t[9] = (char)('0' + temp_d % 10U);
    t[10] = ' '; t[11] = 'C'; t[12] = ' '; t[13] = ' '; t[14] = '\0';
    ILI9341_ShowString(8U, 118U, t, 24U, WHITE, BLUE);

    t[0] = 'H'; t[1] = 'u'; t[2] = 'm'; t[3] = 'i'; t[4] = ':'; t[5] = ' ';
    Fmt2(&t[6], humi_i);
    t[8] = '.'; t[9] = (char)('0' + humi_d % 10U);
    t[10] = ' '; t[11] = '%'; t[12] = 'R'; t[13] = 'H'; t[14] = '\0';
    ILI9341_ShowString(8U, 150U, t, 24U, WHITE, BLUE);

    ILI9341_ShowString(8U, 196U, "DHT11: OK      ", 16U, WHITE, BLUE);
  }
  else
  {
    char st[16];
    st[0] = 'D'; st[1] = 'H'; st[2] = 'T'; st[3] = '1'; st[4] = '1';
    st[5] = ':'; st[6] = ' '; st[7] = 'E'; st[8] = 'R'; st[9] = 'R';
    st[10] = ' '; st[11] = (char)('0' + (dht_state % 10U)); st[12] = ' ';
    st[13] = ' '; st[14] = '\0';
    ILI9341_ShowString(8U, 196U, st, 16U, WHITE, BLUE);

    if ((temp_i != 0U) || (humi_i != 0U))
    {
      t[0] = 'T'; t[1] = 'e'; t[2] = 'm'; t[3] = 'p'; t[4] = ':'; t[5] = ' ';
      Fmt2(&t[6], temp_i);
      t[8] = '.'; t[9] = (char)('0' + temp_d % 10U);
      t[10] = ' '; t[11] = 'C'; t[12] = ' '; t[13] = ' '; t[14] = '\0';
      ILI9341_ShowString(8U, 118U, t, 24U, GRAY, BLUE);

      t[0] = 'H'; t[1] = 'u'; t[2] = 'm'; t[3] = 'i'; t[4] = ':'; t[5] = ' ';
      Fmt2(&t[6], humi_i);
      t[8] = '.'; t[9] = (char)('0' + humi_d % 10U);
      t[10] = ' '; t[11] = '%'; t[12] = 'R'; t[13] = 'H'; t[14] = '\0';
      ILI9341_ShowString(8U, 150U, t, 24U, GRAY, BLUE);
    }
  }
}

/* ---------------------------------------------------------------- 按键逻辑 */
static void Keys_Init(void)
{
  for (uint8_t i = 0U; i < 3U; i++)
  {
    uint8_t v = (HAL_GPIO_ReadPin(GPIOE, keys[i].pin) == GPIO_PIN_SET) ? 1U : 0U;
    keys[i].idle = v;
    keys[i].stable = v;
    keys[i].last = v;
    keys[i].t = HAL_GetTick();
  }
}

static void Key_Action(uint8_t idx)
{
  if (idx == 0U) dt[4] = (uint8_t)((dt[4] + 1U) % 24U);
  if (idx == 1U) dt[5] = (uint8_t)((dt[5] + 1U) % 60U);
  if (idx == 2U) dt[6] = (uint8_t)((dt[6] + 1U) % 60U);
  DrawTime();
  SEG_SetTime(dt[4], dt[5], dt[6]);
}

static void Keys_Scan(void)
{
  uint32_t now = HAL_GetTick();
  for (uint8_t i = 0U; i < 3U; i++)
  {
    uint8_t v = (HAL_GPIO_ReadPin(GPIOE, keys[i].pin) == GPIO_PIN_SET) ? 1U : 0U;
    if (v != keys[i].last)
    {
      keys[i].last = v;
      keys[i].t = now;
    }
    else if (((now - keys[i].t) >= 20U) && (v != keys[i].stable))
    {
      keys[i].stable = v;
      if (v != keys[i].idle)
      {
        Key_Action(i);
      }
    }
  }
}

/* ---------------------------------------------------------------- 串口 */
static volatile uint8_t  s_rx_buf[RX_BUF_SIZE];
static volatile uint16_t s_rx_head = 0U, s_rx_tail = 0U;
static uint8_t s_rx_byte;

static void UART_StartRx(void)
{
  (void)HAL_UART_Receive_IT(&huart1, &s_rx_byte, 1U);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    uint16_t next = (uint16_t)((s_rx_head + 1U) % RX_BUF_SIZE);
    if (next != s_rx_tail)
    {
      s_rx_buf[s_rx_head] = s_rx_byte;
      __DMB();
      s_rx_head = next;
    }
    UART_StartRx();
  }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
  if (huart->Instance == USART1)
  {
    __HAL_UART_CLEAR_OREFLAG(huart);
    UART_StartRx();
  }
}


/* ---------------------------------------------------------------- 上行发送 */
static void UartPutStr(const char *s)
{
  uint16_t n = 0U;
  while (s[n] != '\0') n++;
  if (n > 0U) (void)HAL_UART_Transmit(&huart1, (uint8_t *)s, n, 50U);
}

static void UartPutU16(uint16_t v)
{
  char b[6];
  uint8_t i = 0U, j;
  if (v == 0U) { b[i++] = '0'; }
  while ((v > 0U) && (i < 5U)) { b[i++] = (char)('0' + (v % 10U)); v = (uint16_t)(v / 10U); }
  for (j = 0U; j < (i / 2U); j++)
  {
    char t = b[j]; b[j] = b[i - 1U - j]; b[i - 1U - j] = t;
  }
  (void)HAL_UART_Transmit(&huart1, (uint8_t *)b, i, 50U);
}

/* 发送 ENV,<seq>,<t>.<td>,<h>.<hd>,OK  或  ERR,DHT11,<code> */
static void SendEnvLine(void)
{
  char head[6] = {'E', 'N', 'V', ',', 0, 0};

  if (dht_state == 0U)
  {
    UartPutStr("ENV,");
    UartPutU16(env_seq);
    UartPutStr(",");
    UartPutU16(temp_i);
    UartPutStr(".");
    UartPutU16((uint16_t)(temp_d % 10U));
    UartPutStr(",");
    UartPutU16(humi_i);
    UartPutStr(".");
    UartPutU16((uint16_t)(humi_d % 10U));
    UartPutStr(",OK\r\n");
  }
  else
  {
    UartPutStr("ERR,DHT11,");
    UartPutU16((uint16_t)dht_state);
    UartPutStr("\r\n");
  }
  (void)head;
}

static void ProcessRx(void)
{
  while (s_rx_tail != s_rx_head)
  {
    uint8_t b = s_rx_buf[s_rx_tail];
    __DMB();
    s_rx_tail = (uint16_t)((s_rx_tail + 1U) % RX_BUF_SIZE);

    if (b == 0xFFU)                       /* 探测：重置分组边界，回 INVALID */
    {
      pos = 0U;
      UartPutStr("INVALID\r\n");
      continue;
    }

    UartPutStr("ACK,");
    UartPutU16((uint16_t)(ack & 0xFFU));
    UartPutStr("\r\n");
    ack++;

    packet[pos++] = b;
    if (pos >= 7U)
    {
      pos = 0U;
      if (PacketValid(packet))
      {
        for (uint8_t i = 0U; i < 7U; i++) dt[i] = packet[i];
        DrawTime();
        DrawDate();
        SEG_SetTime(dt[4], dt[5], dt[6]);
        UartPutStr("TIME,OK\r\n");
      }
      else
      {
        UartPutStr("TIME,ERR\r\n");
      }
    }
  }
}

/* ---------------------------------------------------------------- 时钟 */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM6)
  {
    clock_tick = 1U;
  }
}

static void TickClock(void)
{
  dt[6]++;
  if (dt[6] >= 60U)
  {
    dt[6] = 0U;
    dt[5]++;
    if (dt[5] >= 60U)
    {
      dt[5] = 0U;
      dt[4]++;
      if (dt[4] >= 24U) dt[4] = 0U;
    }
  }
}

/* ---------------------------------------------------------------- main */
int main(void)
{
  uint8_t sec_div = 0U;

  HAL_Init();
  SystemClock_Config();
  MX_GPIO_Init();
  MX_USART1_UART_Init();
  MX_TIM6_Init();
  MX_TIM7_Init();
  MX_FSMC_Init();

  DHT11_Poll_Init();
  Keys_Init();

  ILI9341_Init();
  DrawLayout();
  DrawTime();
  DrawDate();
  DrawEnv();

  SEG_SetTime(dt[4], dt[5], dt[6]);

  UART_StartRx();
  HAL_TIM_Base_Start_IT(&htim6);
  HAL_TIM_Base_Start_IT(&htim7);

  while (1)
  {
    ProcessRx();
    Keys_Scan();

    if (clock_tick)
    {
      clock_tick = 0U;
      TickClock();
      DrawTime();
      SEG_SetTime(dt[4], dt[5], dt[6]);

      sec_div++;
      if (sec_div >= 2U)
      {
        uint8_t hi = 0U, hd = 0U, ti = 0U, td = 0U;
        sec_div = 0U;
        dht_state = DHT11_Read(&hi, &hd, &ti, &td);
        if (dht_state == 0U)
        {
          humi_i = hi; humi_d = hd; temp_i = ti; temp_d = td;
        }
        env_seq++;
        DrawEnv();
        SendEnvLine();
      }
    }
  }
}

void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState            = RCC_HSI_ON;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) Error_Handler();

  RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                   | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK) Error_Handler();
}

void Error_Handler(void)
{
  __disable_irq();
  while (1) { }
}
