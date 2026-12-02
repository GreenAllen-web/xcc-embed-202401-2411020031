# 08-10_02_PWM_BreathingLED

嵌入式系统实验：**PWM 调光与按键控制呼吸灯**

西昌学院 · 计算与智能学院 · 2024 级电子信息工程专业 · 李祥宇 2411020031

## 硬件

| 资源 | 连接 |
|---|---|
| K1 | PE0，上拉输入，下降沿 EXTI0 |
| L7 | PF6，TIM10_CH1（AF3），低电平点亮 |
| TIM6 | 1 ms 应用节拍（PSC=83，ARR=999） |
| TIM10 | 10 kHz PWM（PSC=20，ARR=799，PWM1 + 低极性） |

## 三种模式（K1 循环切换）

| 模式 | CCR1 | 现象 |
|---|---|---|
| 0 常亮 | 800 | 最亮 |
| 1 闪烁 | 500 ms 在 0/800 间切换 | 亮 0.5 s、灭 0.5 s |
| 2 呼吸 | 每 5 ms 步进 ±4，0↔800 | 2 s 一轮渐亮渐暗 |

## 关键实现

- `HAL_TIM_PWM_MspInit()`：使能 TIM10 时钟（原工程缺失，导致 PWM 无输出）；
- `Key_Sense()`：拉低 PE4 再读 PE0，兼容 P8 跳线的“矩阵/独立”两种位置；
- 消抖计数改为**纯电平判断**，避免 EXTI 事件反复清零导致 20 ms 确认永远不通过。

## 打开方式

STM32CubeIDE → File → Import → Existing Projects into Workspace → 选择 `STM32CubeIDE/.project`。
