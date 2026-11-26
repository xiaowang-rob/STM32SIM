# demo-26b-motor（核验 26B）

> Wokwi 说明：Blue Pill 模拟器对 FreeRTOS 的 SVC/PSP 首次任务启动支持不完整，本 demo 默认使用**裸机实现**，确保在 Wokwi 中可运行。FreeRTOS 原版保留在 `freertos-reference/`。

## 目标

- 步进电机梯形加减速：加速 → 匀速 → 减速，带位置反馈。
- 串口命令行：`move 400`、`move -200`、`stop`、`help`。
- TIM3 2 kHz 计数由主循环轮询 UIF 产生步进节拍；主循环每 10 ms 做速度规划。
- 主循环轮询 USART1 RXNE → 64 字节环形缓冲 → 回显与行解析（Wokwi 的 NVIC 中断投递不可靠）。

## 接线

| 信号 | STM32 | 步进电机 |
| --- | --- | --- |
| A+ | PA4 | A+ |
| A- | PA5 | A- |
| B+ | PA6 | B+ |
| B- | PA7 | B- |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-26b-motor
pio run
```

打开 Wokwi，在 VS Code 底部终端的 **`Wokwi Terminal`** 中输入（不是 Wokwi 仿真页面的 Serial Monitor 输出区；扩展本身不回显，固件已加 UART 回显）。按回车结束命令。

> 如果本机 Wokwi 扩展的串口输入通道不工作（`rx=0`），可以用 PA1 按键兜底：按一次 `move 400`，再按 `move -200`，再按 `stop`，循环。Wokwi 中按键快捷键为 `b`。

`wokwi.toml` 配置了 `rfc2217ServerPort = 4000`，重启仿真后可用外部串口自动化：`serial.serial_for_url('rfc2217://localhost:4000')`，发送 `help\n`、`move 400\n`。

## 算法

- TIM3：`PSC=7`、`ARR=499` → 2 kHz 步进节拍。
- 轮询：`g_acc += g_speed`，累计到 `STEP_TICK_HZ=2000` 发一步，更新相位和位置。
- 主循环每 10 ms：根据剩余步数与制动距离 `v²/(2a)` 调整速度；`ACCEL=2000 steps/s²`，`MAX_SPEED=2000 steps/s`。
- 400 步行程最大速度约 894 steps/s，加减速合计约 0.9 s；超过约 2000 步才会出现匀速段。

## 验收现象

- 启动打印 `cmd ready`，每秒打印 `pos/target/speed/moving/rx/cmd`。
- 输入 `help` 回车：先回显 `help`，再打印命令帮助。
- `move 400`：`pos` 平滑增到 400，`speed` 先增后减，最后 `moving=0`。
- `move -200`：反向到 -200；`stop` 立即停止。
- `rx` 随输入字节增加，`cmd` 随命令行增加；若 `rx=0`，检查 PA10 接线。

## 关键点

- 步进脉冲在主循环轮询 TIM3 UIF 时产生；不依赖 NVIC，不打印、不阻塞。
- 串口接收改为轮询 RXNE，不依赖 NVIC；环形缓冲单生产者（主循环）/单消费者（主循环）。
- 命令解析在主循环完成，支持半包/粘包；输入会回显。
- FreeRTOS 版本无法在 Wokwi Blue Pill 启动，原因和参考代码见 `freertos-reference/`。
