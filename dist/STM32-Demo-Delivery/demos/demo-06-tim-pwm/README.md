# demo-06-tim-pwm（核验 6）

## 目标

- SysTick 1 ms 异常作为系统心跳，翻转 PA1（Wokwi NVIC 中断不可靠）。
- TIM3_CH1 在 PA6 输出 1 kHz PWM，占空比 0 → 100% → 0 往返。
- 用 Wokwi 逻辑分析仪同时抓 PA1（心跳）、PA6（PWM）、PA9（UART），核对频率与占空比。
- 与 PSC/ARR 计算值对比，不用 `HAL_Delay` 拼周期。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| SysTick 心跳 | PA1 | 逻辑分析仪 D0 |
| TIM3_CH1 PWM | PA6 | 逻辑分析仪 D1 |
| UART TX | PA9 | 串口监视器 RX、逻辑分析仪 D2 |
| UART RX | PA10 | 串口监视器 TX |
| GND | GND | 逻辑分析仪 GND |

## 计算

- HSI 8 MHz，APB1 不分频，TIM3 计数时钟 = 8 MHz；心跳用 SysTick 1 ms。
- SysTick：1 ms 翻转一次，边沿间隔 1 ms（1 kHz 边沿率）。
- TIM3：PSC=7、ARR=999，PWM 频率 1 kHz；`CCR = duty × 1000 / 100`。
- PA1 每 1 ms 翻转一次，方波周期 2 ms，边沿间隔 1 ms。

## 编译与仿真

```bash
cd demos/demo-06-tim-pwm
pio run
```

打开 Wokwi，查看逻辑分析仪；也可用 `wokwi-cli . --vcd-file tim.vcd` 导出 VCD。

## 验收现象

- 逻辑分析仪 PA1 相邻边沿间隔 1 ms（SysTick 1 kHz）。
- PA6 波形频率 1 kHz，占空比从 0 缓慢增到 100% 再降回 0；串口打印 `duty=... CCR=...`。
- VCD 中测量高电平时间 / 周期，与 `CCR/1000` 一致（误差在仿真采样分辨率内）。

## 关键点

- PWM 占空比 = `CCR / (ARR + 1)`；ARR 是周期寄存器，比较值是 CCR。
- SysTick 里只做计数和 GPIO 翻转，不打印。
- 主循环用 `g_ms_ticks` 做非阻塞调度，`printf` 限频到 5 Hz，避免串口成为瓶颈。
