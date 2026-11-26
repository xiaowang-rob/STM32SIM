# demo-26c-freq（核验 26C）

> Wokwi 说明：Blue Pill 对 TIM 输入捕获和 NVIC 中断投递支持不完整，实测 `CC1IF` 会置位但 ISR 不执行、PA0 也收不到 clock-generator/PWM。为保证仿真可运行，本 demo 默认用 **GPIO 边沿轮询 + TIM2 1 MHz 自由计数**。

## 目标

- 测量 PA0 上的方波频率，串口输出频率、周期、平均频率、边沿数。
- 默认信号源：SysTick 每 1 ms 翻转 PA6，diagram 中 PA6 短接 PA0，因此上升沿每 2 ms 一次，频率 **500 Hz**。
- 主循环轮询 PA0 上升沿，读 `TIM2->CNT`（1 MHz，1 count = 1 µs），周期差 `diff` 即 µs；`f = 1e6 / diff`。
- 外部信号：断开 PA6→PA0，把信号接到 PA0；1 kHz 信号应显示 `freq=1000 Hz period=1000 us`。

## 接线

| 信号 | STM32 | 说明 |
| --- | --- | --- |
| 信号源 | PA6 → PA0 | diagram 中一根短接线（SysTick 500 Hz） |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-26c-freq
pio run
```

打开 Wokwi，串口应输出：

```text
[demo-26c] freq=500 Hz period=2000 us avg=500 Hz edges=...
```

## 验收现象

- 默认读数约 500 Hz（允许 ±1 Hz）。
- `edges` 每秒增加约 500；`ovf=0`。
- 断开 PA6→PA0 后读数保持上一次值，程序不阻塞。
- 外部接 1 kHz/10 kHz 方波时，读数分别约 1000/10000 Hz；10 kHz 时量化误差约 ±100 Hz。

## 关键点

- 1 MHz 时基下，1 kHz 的量化误差约 ±0.1%；10 kHz 约 ±1%。
- 16 位 TIM2 在 1 MHz 下 65.5 ms 回绕；低于约 15 Hz 的信号会跨回绕，需要扩展高位。
- 轮询方式不依赖 NVIC；真实板可用 TIM 输入捕获获得同样的结果，参考 `freertos-reference/`。
- 不要把逻辑分析仪当示波器测模拟量；本 demo 只测数字边沿。
