/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    main.c
  * @brief   实验4：PWM 调光与按键控制呼吸灯
  ******************************************************************************
  * 硬件：
  *   K1  -> PE0，上拉，按下低电平，下降沿 EXTI0
  *   L7  -> PF6，低电平点亮，TIM10_CH1 (AF3) PWM
  *   TIM6 提供 1 ms 应用节拍（PSC=83, ARR=999）
  *   TIM10 输出 10 kHz PWM（PSC=20, ARR=799，PWM1 + Low 极性）
  *
  * 三种模式（上电默认 0）：
  *   0 常亮  : CCR1 = 800（有效低电平占空比 100%）
  *   1 闪烁  : 每 500 ms 在 CCR1 = 0 / 800 间切换，完整周期 1 s
  *   2 呼吸  : 每 5 ms 更新一次 CCR1，步进 ±4，范围 0..800，完整周期 2 s
  *
  * 程序结构：EXTI 回调只置事件标志；TIM6 回调只累加 1 ms 计数；
  *           主循环取事件、做 20 ms 消抖、切模式、按时间更新 CCR1。
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "gpio.h"
#include "tim.h"

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */
typedef enum
{
  LED_STEADY = 0,   /* 常亮 */
  LED_BLINK,        /* 闪烁 */
  LED_BREATH        /* 呼吸 */
} led_mode_t;
/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
/* ---- 任务4：呼吸速度参数。2 s 版本 = 步进 4；4 s 版本 = 步进 2 ---- */
#define BREATH_STEP_2S    4
#define BREATH_STEP_4S    2
#define BREATH_STEP       BREATH_STEP_2S   /* 改为 BREATH_STEP_4S 即为 4 s 版本 */

#define BREATH_UPDATE_MS  5U       /* 每 5 ms 更新一次 CCR1 */
#define BLINK_HALF_MS     500U     /* 闪烁翻转间隔 500 ms */
#define KEY_CONFIRM_MS    20U      /* 连续 20 ms 确认按下 / 释放 */
/* USER CODE END PD */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
static volatile uint32_t s_tick_ms   = 0U;   /* TIM6 中断累加的 1 ms 计数 */
static volatile uint8_t  s_key_event = 0U;   /* EXTI0 置位的候选事件 */

static led_mode_t s_mode      = LED_STEADY;
static uint16_t   s_ccr       = PWM_PERIOD;  /* 当前比较值 0..800 */
static int16_t    s_dir       = 1;           /* 呼吸方向：+1 变亮，-1 变暗 */
static uint32_t   s_blink_ms  = 0U;          /* 闪烁计时基准 */
static uint32_t   s_breath_ms = 0U;          /* 呼吸计时基准 */

static uint8_t    s_key_low_ms  = 0U;        /* 连续低电平采样计数 */
static uint8_t    s_key_high_ms = 0U;        /* 连续高电平采样计数 */
static uint8_t    s_key_locked  = 0U;        /* 已确认按下，等待释放 */
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static uint8_t Key_TakeEvent(void);
static void    Key_Service(void);
static void    Led_NextMode(void);
static void    Led_Service(uint32_t now);
/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/**
  * @brief  取出并清除 EXTI 候选事件（短临界区，避免丢失边沿）。
  * @retval 1 表示自上次取走以来至少发生过一次下降沿
  */

/* ---- 兼容两种跳线位置：矩阵模式下 K1 只把 PE4 与 PE0 短接，并不接地 ----
   这里先拉低 PE4 再读 PE0，等于自己做一次“行扫描”；
   P8 在 2-3（独立按键）时 PE0 直接被按键接地，同样读到低电平。 */
static uint8_t Key_Sense(void)
{
  uint8_t low;

  GPIOE->BSRR = (uint32_t)(1U << (4U + 16U));       /* PE4 输出高 */
  GPIOE->BSRR = (uint32_t)(1U << 4U);               /* 再拉低 */
  for (volatile uint32_t d = 0U; d < 20U; d++) { __NOP(); }
  low = ((GPIOE->IDR & 0x0001U) == 0U) ? 1U : 0U;   /* 读 PE0 */
  GPIOE->BSRR = (uint32_t)(1U << 4U);               /* 恢复高电平 */
  GPIOE->BSRR = (uint32_t)(1U << (4U + 16U));

  if (low != 0U)
  {
    return 1U;
  }
  return (HAL_GPIO_ReadPin(KEY_GPIO_PORT, KEY_GPIO_PIN) == GPIO_PIN_RESET) ? 1U : 0U;
}

static uint8_t Key_TakeEvent(void)
{
  uint8_t  ev;
  uint32_t primask = __get_PRIMASK();

  __disable_irq();
  ev = s_key_event;
  s_key_event = 0U;
  __set_PRIMASK(primask);

  return ev;
}

/**
  * @brief  1 ms 调用一次：按键采样、20 ms 消抖、长短按判定。
  *         按下只切换一次；连续 20 ms 高电平确认释放后才允许下一次。
  */
static void Key_Service(void)
{
  uint8_t pressed;
  (void)Key_TakeEvent();          /* 取走 EXTI 事件，计数改为纯电平判断 */

  pressed = Key_Sense();

  if (pressed != 0U)
  {
    s_key_high_ms = 0U;
    if (s_key_low_ms < KEY_CONFIRM_MS)
    {
      s_key_low_ms++;
    }
  }
  else
  {
    s_key_low_ms = 0U;
    if (s_key_high_ms < KEY_CONFIRM_MS)
    {
      s_key_high_ms++;
    }
  }

  if ((s_key_locked == 0U) && (s_key_low_ms >= KEY_CONFIRM_MS))
  {
    s_key_locked = 1U;            /* 按下确认，只切换一次 */
    Led_NextMode();
  }
  else if ((s_key_locked != 0U) && (s_key_high_ms >= KEY_CONFIRM_MS))
  {
    s_key_locked = 0U;            /* 释放确认，允许下一次按下 */
  }
}

/**
  * @brief  切换灯效模式，并复位该模式需要的亮度与计时基准。
  */
static void Led_NextMode(void)
{
  s_mode = (led_mode_t)(((uint8_t)s_mode + 1U) % 3U);

  switch (s_mode)
  {
    case LED_STEADY:
      s_ccr = PWM_PERIOD;
      break;
    case LED_BLINK:
      s_ccr      = 0U;
      s_blink_ms = s_tick_ms;
      break;
    case LED_BREATH:
    default:
      s_ccr       = 0U;
      s_dir       = 1;
      s_breath_ms = s_tick_ms;
      break;
  }

  __HAL_TIM_SET_COMPARE(&htim10, PWM_CHANNEL, s_ccr);
}

/**
  * @brief  按当前模式和时间条件更新 CCR1（非阻塞）。
  * @param  now 当前 1 ms 计数
  */
static void Led_Service(uint32_t now)
{
  switch (s_mode)
  {
    case LED_STEADY:
      s_ccr = PWM_PERIOD;
      break;

    case LED_BLINK:
      if ((uint32_t)(now - s_blink_ms) >= BLINK_HALF_MS)
      {
        s_blink_ms += BLINK_HALF_MS;
        s_ccr = (s_ccr != 0U) ? 0U : PWM_PERIOD;
      }
      break;

    case LED_BREATH:
    default:
      if ((uint32_t)(now - s_breath_ms) >= BREATH_UPDATE_MS)
      {
        int32_t next;

        s_breath_ms += BREATH_UPDATE_MS;
        next = (int32_t)s_ccr + (int32_t)s_dir * BREATH_STEP;

        if (next >= (int32_t)PWM_PERIOD)
        {
          next  = (int32_t)PWM_PERIOD;
          s_dir = -1;                       /* 到达最亮，转为变暗 */
        }
        else if (next <= 0)
        {
          next  = 0;
          s_dir = 1;                        /* 到达最暗，转为变亮 */
        }
        s_ccr = (uint16_t)next;
      }
      break;
  }

  __HAL_TIM_SET_COMPARE(&htim10, PWM_CHANNEL, s_ccr);
}

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{
  uint32_t served;

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_TIM6_Init();
  MX_TIM10_Init();
  /* USER CODE BEGIN 2 */

  /* 启动 PWM：上电默认常亮，CCR1 = 800（低电平占空比 100%） */
  __HAL_TIM_SET_COMPARE(&htim10, PWM_CHANNEL, PWM_PERIOD);
  HAL_TIM_PWM_Start(&htim10, PWM_CHANNEL);

  s_mode  = LED_STEADY;
  s_ccr   = PWM_PERIOD;
  served  = s_tick_ms;

  /* 启动 1 ms 应用节拍 */
  HAL_TIM_Base_Start_IT(&htim6);

  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t now = s_tick_ms;

    if (now != served)               /* 每 1 ms 服务一次，无阻塞等待 */
    {
      served = now;
      Key_Service();                 /* 取事件 + 消抖 + 切模式 */
      Led_Service(now);              /* 按模式与时间更新 CCR1 */
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 168;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/**
  * @brief  TIM6 更新中断：只累加 1 ms 应用节拍。
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TICK_TIM)
  {
    s_tick_ms++;
  }
}

/**
  * @brief  EXTI 回调：只记录候选事件，不做消抖、不跑灯效。
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == KEY_GPIO_PIN)
  {
    s_key_event = 1U;
  }
}

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
