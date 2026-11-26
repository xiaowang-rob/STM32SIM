# demo-26a-daq（核验 26A）

> Wokwi 说明：Blue Pill 模拟器不能完成 FreeRTOS 的 SVC/PSP 启动，本 demo 默认使用**裸机实现**：TIM2 1 kHz 标志 + 主循环 ADC + 环形缓冲 + UART 命令环形缓冲。FreeRTOS 原版在 `freertos-reference/`。

## 目标

- 串口命令行数据采集器：`start` / `stop` / `dump` / `help`。
- 1 kHz ADC 采样（PA0 电位器），写入 1024 点 RAM 环形缓冲。
- TIM2 1 kHz 计数由主循环轮询 UIF 置采样标志；主循环读 ADC 并写缓冲。
- 主循环轮询 USART1 RXNE → 64 字节环形缓冲 → 回显/解析（Wokwi 的 NVIC 中断投递不可靠）。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 电位器 | PA0 | `pot1:SIG`，VCC/GND |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-26a-daq
pio run
```

打开 Wokwi，在 `Wokwi Terminal` 中输入 `start` 回车，等几秒再 `stop`、`dump`。

> 如果本机 Wokwi 扩展的串口输入通道不工作，可以用 PA1 按键兜底：按一次 `start`，再按 `stop`，再按 `dump`，循环。Wokwi 中按键快捷键为 `b`。

## 验收现象

- `start` 后每秒 `samples` 增加约 1000。
- `stop` 后 `samples` 停止增长。
- `dump` 输出最近 64 个样本的索引与码值；拖动电位器后样本值变化。
- `help` 列出命令；未知命令有提示。

## 关键点

- ISR 只置标志，不读 ADC；主循环完成转换与入缓冲。
- 环形缓冲写指针只在主循环更新；命令环形缓冲为 ISR 单生产者/主循环单消费者。
- 命令解析用行缓冲，不在 ISR 中解析。
- 缓冲区 2 KB，RAM 占用约 2.5 KB。
