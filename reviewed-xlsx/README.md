# 复核版 xlsx（已按学校 9 条必须改 + 8 条建议改）

原目录 `/home/wxd/data/嵌入式系统能力自查` 在当前环境是**只读挂载**，无法直接覆盖原文件。修订版放在本目录，确认无误后手动替换：

> 仿真版说明表 B12 已增加 Wokwi 兜底条款：NVIC/TIM 中断或 FreeRTOS 启动受模拟器限制时，允许用轮询、SysTick 或裸机等价实现完成同一功能与验收现象，但须在报告中注明实际实现路径；真实板仍按题目规定的 EXTI/TIM/FreeRTOS 机制完成。这样本轮 demo 的轮询/裸机实现与清单口径一致。

```bash
cd "/home/wxd/data/STM32 Demo"
cp "reviewed-xlsx/《嵌入式系统》课程能力自查清单-按Python版排版（Wokwi 仿真版）（请王伟复核）.xlsx" \
   "/home/wxd/data/嵌入式系统能力自查/"
cp "reviewed-xlsx/《嵌入式系统》课程能力自查清单-按Python版排版（STM32F103C8T6 实物版）（请王伟复核）.xlsx" \
   "/home/wxd/data/嵌入式系统能力自查/"
```

如果 `机器人工程与自动化专业能力清单_课程映射与达成时间（复核确认版本）/` 也需要同步，替换后再复制一份到该目录。原文件若在 LibreOffice 中打开，请先关闭/重载，避免覆盖。

## 9 条必须改

| # | 改动 |
| --- | --- |
| 1 | 仿真版第 20 项：SPI2（PB12–PB15）改为 **SPI1（PA5 SCK / PA6 MISO / PA7 MOSI / CS→PA4）**，与仓库 `demo-20-sdcard` 一致；删除“避开 PA6”的理由，改为“各 demo 独立，PA6 在本 demo 只作 SPI1 MISO”。 |
| 2 | 仿真版第 16 项：手动粘贴 300 帧改为 `wokwi-cli . --interactive < frames.txt` 自动注入；Sheet2 B62 同步。 |
| 3 | 仿真版第 7/17/22 项及 Sheet2 B5/B21/B55：删除“Wokwi 不支持 DMA/IWDG”“ADC2 未实现”“DMA ❌/IWDG ❌”等表述；第 22 项只保留 POR/PIN/SOFT/WWDG 四类复位源。 |
| 4 | 两份清单的冻结窗格：仿真版 `C34 → C4`，实物版 `C7 → C4`。 |
| 5 | 仿真版 Sheet2 B8/B51/B64：改为“28 个 demo，见根 README 与 plan.md”，删除“27 个 demo”“目录名由课程组补齐”。 |
| 6 | 实物版 Sheet2 B75：32.768 kHz 晶振加“若板上已焊；未焊用 LSI 或外接晶振”。 |
| 7 | 实物版 Sheet2 B76：编码器方案改为“I2C1 重映射到 PB8/PB9，释放 PB6/PB7 给 TIM4 编码器；A/B 相用 PB0/PB1 模拟”；实物版 C29 同步。 |
| 8 | 仿真版 C4：`pio init --board` → `pio project init --board bluepill_f103c8`。 |
| 9 | 仿真版 A2/B4：平台名 `stm32` → `ststm32`，与 `platform = ststm32` 统一。 |

## 8 条建议改

1. 第 10/11/13/14 项前向依赖：第 13 项改为“裸机版用深递归即可复现，FreeRTOS 版可选”；第 14 项改为“可用 demo-11 的 MPU6050 最小 I2C 读取，与第 19 项并行”；第 14 项末尾注明裸机必做、RTOS 可选。
2. 仿真版第 19 项：改为“100 Hz 采样、10 Hz 经串口打印”，与 `demo-19-mpu6050` 一致。
3. 仿真版第 26 项：删除 `wokwi-servo` 与“两者都无位置回读”，只保留 stepper；C 方案改为“TIM 计数 + 边沿检测 + 信号源（clock-generator 或内部 PWM）”。
4. 仿真版第 8 项：改为“demo-08 已配置 gdbServerPort 与 launch.json”，不再写“加/配”。
5. 仿真版第 13 项：删除“CYCCNT 为 0 仍算达成”，改为必须确认 `DEMCR.TRCENA=1`、`DWT.CTRL.CYCCNTENA=1` 且 CYCCNT 递增。
6. 实物版 Sheet2 B20：`100 nF/10 μF（核验21 的 RC 滤波）` → `（核验26C 的 RC 滤波、去耦用）`。
7. 两份清单的重复“评定口径”：B39/B37 改为“同第 13 行「评级门槛」，不重复展开”。
8. 实物版 D25：“WWDG 本项未实现，仅作原理了解” → “WWDG 仅作原理了解”。

## 已同步的 Wokwi 可运行性改动

- `demo-26b`：PA1 按键 `move 400 / move -200 / stop` 已实测可用；串口 RX 改为轮询 RXNE。
- `demo-26a`：PA1 按键 `start / stop / dump`；UART/TIM2 改为轮询。
- `demo-16`：UART RX 改为轮询环形缓冲。
- `demo-26c`：实测 `freq=499 Hz`（SysTick 翻转 PA6 → PA0，GPIO 边沿轮询 + TIM2 1 MHz 计数）。
- `demo-23`：默认只输出可读文本，原始二进制帧改为 `-DRAW_FRAMES` 可选。
- 全量编译：`built 28 demos, fail=0`。

## 校验结果（2026-11-26）

- `pio run`：28/28 demo 编译通过。
- `diagram.json`：28 个全部可解析，部件/引脚引用无未知项；所有 demo 的必需文件齐全。
- xlsx：两份修订版均可被 LibreOffice 无头模式转 PDF；修订前后**单元格样式属性 0 差异**；冻结窗格均为 `C4`；sharedStrings 的 `count/uniqueCount` 与条目数一致。
- 第 16 项帧生成器：`make_frames.py` 生成 300 帧，解析结果 `frames_ok=300 crc_err=0 frame_err=0 lost=0 seq_first=0 seq_last=299`。
- demo-26c 实测：GDB 读到 `g_edges=5707`、`g_freq=499`，PA6→PA0 信号有效。

## plan.md 状态

`plan.md` 是早期草稿，已经过时，不再作为实现或验收依据。当前以两份复核版 xlsx 和仓库根 `README.md` 为准；两者不一致时，以复核版 xlsx 为准。
- 依赖 NVIC 中断的 demo（05/06/07/08/10/12/13/14/15/17/18/19）尚未全部改为轮询/SysTick；Wokwi Blue Pill 上可能跑不出验收现象，需按 26c 的方式逐项处理。

## 可执行性第二轮回退（2026-11-26）

为满足“全部以可执行为首要目标”，以下 demo 已去掉对 NVIC/TIM 中断投递的依赖：

- demo-05：PA3 下降沿主循环轮询，保留标志/计数/逻辑分析仪现象。
- demo-06：SysTick 1 kHz 心跳翻转 PA1；TIM3 CH1 PWM 保留。
- demo-08：GDB 断点改到 `SysTick_Handler`，`g_isr_count` 递增。
- demo-12：SysTick 作为“高优先级异常”抢占主循环忙等，不再依赖两个 TIM 中断。
- demo-13：DWT 测直接函数调用与多一层转发的周期开销。
- demo-14：SysTick 1 kHz 作为 ISR，64 位竞态仍可复现。
- demo-15：SysTick 翻转 PA2 心跳。
- demo-17：SysTick 1 kHz 作为 writer，主循环 reader + PRIMASK。
- demo-18：主循环 `HAL_GetTick` 20 ms 发送 50 Hz 帧。
- demo-19：主循环 `HAL_GetTick` 10 ms 采样 100 Hz、10 Hz 打印。
- demo-26b：TIM3 UIF 改为主循环轮询，PA1 按键仍可用。
- demo-16/26a/26c/23：前一轮已改为轮询/文本输出。

全量编译仍为 `built 28 demos, fail=0`。

仍需真机/后续验证：demo-09 HardFault、demo-10 的 `FAULT_PRIO` 变体、demo-20 SD 卡、demo-21 HSE 72 MHz、demo-22/28 的 Flash 写与 WWDG。
