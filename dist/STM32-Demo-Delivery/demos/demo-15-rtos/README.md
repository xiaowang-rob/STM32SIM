# demo-15-rtos（核验 15）

> Wokwi 说明：Blue Pill 模拟器不能完成 FreeRTOS 的 SVC/PSP 首次任务启动（会停在 `prvTaskExitError`）。本 demo 默认使用**裸机协作调度器**演示任务周期、优先级顺序与饥饿；FreeRTOS V11.3.3 原版保留在 `freertos-reference/` 和 `lib/freertos/`。

## 目标

- 3 个周期“任务”：10 ms（优先级 3）、100 ms（2）、1 s（1）。
- 统计任务（优先级 5）每秒打印任务表、计数与模拟栈余量，对应 FreeRTOS 的 `vTaskList` / `uxTaskGetStackHighWaterMark`。
- 第 5~15 秒让 10 ms 任务忙等 200 ms，并跳过 100 ms/1 s 任务，观察低优先级任务计数停滞。
- SysTick 1 kHz 异常翻转 PA2，作为节拍观测。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 心跳 | PA2 | 逻辑分析仪 D0（1 kHz 边沿） |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-15-rtos
pio run
```

打开 Wokwi，串口每秒输出：

```text
[demo-15] t=1 s hog=0 t10=... t100=... t1s=...
Name   State Prio Count StackFree
t10    R     3    ...
...
```

## 验收现象

- 正常情况下 `t10` 约为 `t100` 的 10 倍，`t100` 约为 `t1s` 的 10 倍。
- 第 5~15 秒 `hog=1`：`t100/t1s` 计数几乎停住，`t10` 仍增长；`stats` 仍能打印（最高优先级）。
- 任务表 `State` 在 hog 期间把低优先级标为 `B`，`StackFree` 为模拟值。

## 关键点

- 协作式调度没有抢占：高优先级任务不让出，低优先级只能等待；真实 FreeRTOS 还会受 SysTick/时间片影响。
- 裸机版用 `HAL_GetTick` 做周期判断，所有“任务”在主循环顺序执行；不要把它当成真正的抢占式 RTOS。
- FreeRTOS 原版需要完整 NVIC/SVC/PSP 支持；Wokwi Blue Pill 不满足，真实板或 Wokwi Nucleo-C031C6 可运行。
- FreeRTOS 原版的 RAM 账与 3 任务配置见 `freertos-reference/README.md`。
