# 1103_UART_Mobile_Web

嵌入式系统实验：**串口上报与手机网页监测**

西昌学院 · 计算与智能学院 · 2024 级电子信息工程专业 · 李祥宇 2411020031

## 数据通路

```
DHT11 ──PC13──> STM32F407 ──USART1(115200,USB)──> 电脑 server.py ──HTTP:8765──> 手机页面
                  └─ ILI9341 显示 / TIM6 走时 / 数码管 / 按键
```

## 协议

| 方向 | 报文 | 说明 |
|---|---|---|
| 板 → PC | `ENV,<seq>,<t>.<td>,<h>.<hd>,OK` | 每 2 s 一条 |
| 板 → PC | `ERR,DHT11,<code>` | 采集失败，保留上次有效读数 |
| 板 → PC | `ACK,<n>` | 每收到 1 字节应答一次 |
| PC → 板 | `0xFF` | 探测，板子回 `INVALID` 并清零分组位置 |
| 板 → PC | `TIME,OK` / `TIME,ERR` | 只有真实 7 字节日期包才回 |

## 运行

```powershell
py -m pip install -r requirements.txt
py server.py --list              # 确认 COM
py server.py --port COM3 --http 8765
```

- 本机：<http://127.0.0.1:8765/>
- 手机：`http://<电脑局域网IP>:8765/`（需放行防火墙 8765，见 `放行防火墙_管理员运行.bat`）

## 目录

| 路径 | 内容 |
|---|---|
| `Core/` `Drivers/` `STM32CubeIDE/` | 开发板工程（CubeIDE 可直接导入） |
| `server.py` `web/index.html` | 上位机与手机页面 |
| `docs/` | 实验报告、时序图、页面截图 |
| `测试证据.txt` | `/api/data`、`/api/sync` 的实测输出 |
