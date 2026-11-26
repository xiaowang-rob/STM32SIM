# demo-17-mutex（核验 17）

> Wokwi 说明：Blue Pill 模拟器不能完成 FreeRTOS 的 SVC/PSP 启动，本 demo 默认使用**裸机实现**：SysTick 1 kHz 异常作为 writer，主循环作为 reader，用 PRIMASK 临界区保护快照。FreeRTOS 原版在 `freertos-reference/`。

## 目标

- SysTick 1 kHz 异常更新共享结构 `{seq, a, b}`。
- 主循环读取并校验 `a == seq && b == ~seq`，默认关中断复制快照，`bad` 应为 0。
- `-DNO_MUTEX`：不关中断，复现读—改—写竞态，`bad` 增长。
- 主循环每 200 ms 喂 WWDG；`-DWWDG_FAULT` 在 5 s 后停止喂狗，约 262 ms 后复位。
- 复位源为 WWDG 时不再重复触发，打印 `recovered after WWDG reset`。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-17-mutex
pio run
```

复现无保护错乱：

```ini
build_flags = -DNO_MUTEX
```

验证 WWDG 复位：

```ini
build_flags = -DWWDG_FAULT
```

## WWDG 窗口

- PCLK1 = 8 MHz，`WWDG_PRESCALER_8`：244.14 Hz，1 tick ≈ 4.096 ms。
- `Counter=0x7F`、`Window=0x5F`：约 131 ms 后进入窗口，约 262 ms 超时；喂狗周期 200 ms。

## 验收现象

- 默认：`bad=0`，`reads` 持续增长。
- `NO_MUTEX`：`bad` 快速增长；改回临界区后 `bad=0`。
- `WWDG_FAULT`：约 5.26 s 后复位，串口重新启动并打印 `WWDG` 与 `recovered`，之后正常喂狗。

## 关键点

- 裸机“互斥量”用 `__disable_irq/__enable_irq` 保存/恢复 PRIMASK；临界区只包住 3 个字段的快照。
- `volatile` 只保证每次访问内存，不保证 3 个字段的原子快照。
- WWDG 是窗口看门狗，喂得太早也会复位。
- FreeRTOS 原版的互斥量、优先级继承与两个任务在 `freertos-reference/main.c`。
