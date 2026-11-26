# demo-08-debug（核验 8）

## 目标

- 在 Wokwi 上使用 VS Code + `cppdbg` + `arm-none-eabi-gdb` 调试。
- 在 SysTick_Handler（1 kHz 心跳）处下断点，单步、查看 Watch 与外设寄存器（SVD）。
- 区分 PlatformIO 调试与 Wokwi GDB 调试：前者可在烧录后接 GDB，后者由 Wokwi 的 `gdbServerPort = 3333` 提供 stub。

## 接线

复用 `demo-06`：PA1 心跳、PA6 PWM、PA9/PA10 串口；逻辑分析仪可选。

## 编译

```bash
cd demos/demo-08-debug
pio run
```

## 调试步骤

1. VS Code 打开 `demos/demo-08-debug` 目录（工作区根）。
2. `F1` → `Wokwi: Start Simulator`，Wokwi 会在 3333 端口等待 GDB，仿真暂停。
3. `F5` 选择 **Wokwi GDB (demo-08)**。
4. 在 `HAL_TIM_PeriodElapsedCallback` 的 `g_isr_count++` 处下断点。
5. 命中后：
   - Watch：`g_ms_ticks`、`g_isr_count`、`g_duty`、`htim2.Instance->CNT`。
   - Call Stack：确认从 `SysTick_Handler` 进入，`g_isr_count` 递增。
   - SVD：查看 `TIM3->CCR1`、`SysTick` 相关寄存器。
6. 继续运行，观察 `g_isr_count` 每秒约增加 1000。

> `launch.json` 已被 `.gitignore` 排除；clone 后从 `demos/demo-08-debug/.vscode/launch.json` 模板复制，或直接使用本目录已提供的文件。

## 验收现象

- GDB 成功连接 `localhost:3333`，断点命中，调用栈可见。
- Watch 中 `g_isr_count` 随继续运行递增。
- 能解释：断点停在中断里不是“程序死机”，而是调试器暂停了内核。

## 关键点

- `.elf` 带调试符号；`.bin` 只用于烧录/仿真加载。
- 调试器暂停会显著影响时序测量，测 DWT 周期时应关闭断点（见 demo-13）。
- Wokwi 的 GDB stub 与真实 ST-Link 的调试流程不同，但 `launch.json` 的 `program`、`miDebuggerPath`、`miDebuggerServerAddress` 三个字段作用相同。
