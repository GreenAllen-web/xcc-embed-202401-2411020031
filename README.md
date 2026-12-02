# xcc-embed-202401-2411020031

西昌学院 · 计算与智能学院 · 2024 级电子信息工程专业 · 李祥宇 2411020031
课程：嵌入式系统（STM32F407ZET6）

两个实验以文件夹形式存放：

| 文件夹 | 实验 | 内容 |
|---|---|---|
| `08-10_02_PWM_BreathingLED/` | PWM 调光与按键控制呼吸灯 | CubeIDE 工程（Core/Drivers/STM32CubeIDE）、README、实验报告与时序图（docs/） |
| `1103_UART_Mobile_Web/` | 串口上报与手机网页监测 | CubeIDE 固件工程、上位机 `server.py`、手机页面 `web/index.html`、测试证据与实验报告（docs/） |

## 快速运行

**PWM 呼吸灯**：STM32CubeIDE 导入 `08-10_02_PWM_BreathingLED/STM32CubeIDE/.project`，编译下载；
K1 切换 常亮 → 闪烁 → 呼吸（K1=PE0，L7=PF6，TIM10 输出 10 kHz PWM）。

**串口上报 + 网页**：

```powershell
cd 1103_UART_Mobile_Web
py -m pip install -r requirements.txt
py server.py --list
py server.py --port COM3 --http 8765
```

浏览器打开 <http://127.0.0.1:8765/>，手机（同一 Wi-Fi）打开 `http://<电脑IP>:8765/`。
协议：`ENV,<seq>,<t>,<h>,OK` / `ERR,DHT11,<code>` / `ACK,<n>` / `INVALID` / `TIME,OK`。
