# 嵌入式系统 · PlatformIO + Wokwi 仿真 demo

本仓库是《嵌入式系统》能力自查的 **28 个 Wokwi 仿真 demo**，按核验编号组织。学生先看自查表中要做的核验项，再从下面的索引找到对应 demo，按 demo 的 README 完成编译、仿真、观察现象并留证据。

每个 `demos/demo-NN-*` 都是可以独立打开、编译、仿真的 PlatformIO 工程。

## 快速开始

```bash
# 1. 安装 PlatformIO Core 与 Wokwi for VS Code 扩展
# 2. 把 PlatformIO 加入 PATH（pio 不在系统 PATH 时）
export PATH="$HOME/.platformio/penv/bin:$PATH"
pio --version

# 3. 编译某个 demo
pio run -d demos/demo-02-blink

# 4. 在 VS Code 中打开某个 demo 目录，F1 -> "Wokwi: Start Simulator"
# 5. 或使用 Wokwi CLI（需要 WOKWI_CLI_TOKEN）
cd demos/demo-02-blink
wokwi-cli . --timeout 20000 --serial-log-file serial.log
```

公共约定：目标板 `bluepill_f103c8`，框架 `stm32cube`，系统时钟默认 HSI 8 MHz（demo-21 对比 72 MHz）。
引脚约定见每个 demo 的 README；所有 `diagram.json` 已预先连线，打开即可仿真。

## 学生使用方式

1. 在自查表里选定核验项，按下面的索引进入对应的 `demos/demo-NN-*`。
2. 读该 demo 的 `README.md`：目标、接线、编译、仿真步骤、验收现象。
3. 在 VS Code 中**打开该 demo 目录**（不是仓库根目录），执行 `pio run`，再 `F1` → `Wokwi: Start Simulator`。
4. 记录证据：串口日志、逻辑分析仪截图、GDB Watch、`git log` 等，填回自查表。

更完整的操作说明、证据要求和常见问题见 [`STUDENT_GUIDE.md`](STUDENT_GUIDE.md)。

> 能力自查表由课程另行发放，不在本仓库内；仓库只提供可运行的 demo 与复现说明。

## demo 索引

| 编号 | 目录 | 对应核验 | 主题 | 状态 |
| --- | --- | --- | --- | --- |
| 02 | `demos/demo-02-blink` | 1-2 | 工程结构、编译产物、PC13 闪烁 | ✅ |
| 03 | `demos/demo-03-serial` | 3 | USART1 + printf 重定向、CLI 串口日志 | ✅ |
| 04 | `demos/demo-04-gpio` | 4 | GPIO 输入、20 ms 消抖、三档状态机 | ✅ |
| 05 | `demos/demo-05-exti` | 5 | PA3 下降沿轮询（Wokwi 兜底）、标志/计数 | ✅ |
| 06 | `demos/demo-06-tim-pwm` | 6 | SysTick 1 kHz 心跳、TIM3 CH1 PWM | ✅ |
| 07 | `demos/demo-07-adc` | 7 | ADC1_IN0 轮询、码值/电压打印 | ✅ |
| 08 | `demos/demo-08-debug` | 8 | GDB 断点、Watch、SVD | ✅ |
| 09 | `demos/demo-09-hardfault` | 9 | HardFault 取栈、CFSR/HFSR、addr2line | ✅ |
| 10 | `demos/demo-10-fault` | 10 | 三类故障注入（时钟/栈溢出/优先级） | ✅ |
| 11 | `demos/demo-11-analyzer` | 11 | 逻辑分析仪看 UART 与 I2C 时序 | ✅ |
| 12 | `demos/demo-12-nvic` | 12 | SysTick 抢占主循环（NVIC 兜底） | ✅ |
| 13 | `demos/demo-13-dwt` | 13 | DWT->CYCCNT 测中断延迟 | ✅ |
| 14 | `demos/demo-14-race` | 14 | 64 位计数器竞态与临界区修复 | ✅ |
| 15 | `demos/demo-15-rtos` | 15 | 裸机协作调度 + 任务表；FreeRTOS 参考 | ✅ |
| 16 | `demos/demo-16-queue` | 16 | UART RX 轮询 → 环形缓冲 → 主循环解析；FreeRTOS 参考 | ✅ |
| 17 | `demos/demo-17-mutex` | 17 | PRIMASK 临界区 + WWDG；FreeRTOS 参考 | ✅ |
| 18 | `demos/demo-18-protocol` | 18 | 0xAA55 帧 + CRC16 + 状态机解析 | ✅ |
| 19 | `demos/demo-19-mpu6050` | 19 | I2C MPU6050、WHO_AM_I、三轴上报 | ✅ |
| 20 | `demos/demo-20-sdcard` | 20 | SPI microSD、CSD、扇区读写校验 | ✅ |
| 21 | `demos/demo-21-clock` | 21 | HSI 8 MHz → PLL 72 MHz、DWT 对比 | ✅ |
| 22 | `demos/demo-22-reset` | 22 | RCC->CSR 复位源、参数 CRC、WWDG | ✅ |
| 23 | `demos/demo-23-layered` | 23 | app / bsp / HAL 分层工程 | ✅ |
| 24 | `demos/demo-24-ci` | 24 | build/sim 脚本、GitHub Actions、wokwi-cli | ✅ |
| 25 | `demos/demo-25-git` | 25 | 实际 Git 历史、`.gitignore`、检查脚本 | ✅ |
| 26a | `demos/demo-26a-daq` | 26 | 串口命令行数据采集器（裸机；FreeRTOS 参考） | ✅ |
| 26b | `demos/demo-26b-motor` | 26 | 步进电机梯形加减速（裸机；FreeRTOS 参考） | ✅ |
| 26c | `demos/demo-26c-freq` | 26 | GPIO 边沿轮询 + TIM2 计数频率计（裸机；FreeRTOS 参考） | ✅ |
| 28 | `demos/demo-28-recovery` | 28 | I2C 断线检测、重连、参数与 WWDG 恢复 | ✅ |

> 核验 27（跨环境复现）不单独建 demo，按 `demo-26a/b/c` 任一工程的 README 在另一台机器复现。

## 目录约定

```
demos/<demo-name>/
  platformio.ini     # 固定 env:bluepill_f103c8
  wokwi.toml         # firmware / elf / gdbServerPort
  diagram.json       # 预先连线，打开即仿真
  src/main.c         # 应用代码
  include/main.h     # 板级宏与对外声明
  README.md          # 目标、接线、编译、仿真、验收
```

- `demos/_template/`：新建 demo 的模板。
- Wokwi Blue Pill 对 FreeRTOS 的 SVC/PSP 首次任务启动模拟不完整：demo-15/16/17/26a/b/c 默认提供裸机可运行实现。
- FreeRTOS V11.3.3 源码与 Cortex-M3 port 保留在 `demos/demo-15-rtos/lib/freertos/`；各 demo 的 FreeRTOS 原版放在其 `freertos-reference/` 目录，不作为默认构建。
- 裸机实现覆盖相同的功能/验收现象；FreeRTOS 版本需真实板或 Wokwi Nucleo-C031C6 等支持完整的板子。
- 不提交 `.pio/`、`*.bin`、`*.elf`、`serial.log`、`wokwi.vcd`。

## 工具链版本

- PlatformIO Core 6.2.0，`platform = ststm32`（本地缓存版本见 `.pio` 构建日志）
- 编译器 `arm-none-eabi-gcc 7.2.1`（PlatformIO `toolchain-gccarmnoneeabi`）
- Wokwi for VS Code 4.x；`wokwi-cli` 0.29.x
- FreeRTOS-Kernel V11.3.3（仅 demo-15 内置源码）
