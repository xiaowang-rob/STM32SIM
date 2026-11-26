# demo-14-race（核验 14）

## 目标

- 64 位计数器在主循环（任务）和 SysTick 1 kHz 异常中同时 `++`，先不加保护跑 10 秒。
- 比较 `expected = main_ops + isr_ops` 与最终 `counter`，复现漏计。
- 加 `-DRACE_FIXED` 用 PRIMASK 临界区保护，重跑后 `lost = 0`。
- 说明临界区长度对中断延迟的影响。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| SysTick 翻转 | PA2 | 逻辑分析仪 D0（1 kHz，周期 1 ms） |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-14-race
pio run
```

修复版：

```ini
build_flags = -DRACE_FIXED
```

打开 Wokwi，等待约 10 秒，串口输出 `RESULT`。

## 验收现象

- 默认模式：`lost` 大于 0（典型为个位数到几十），且每轮重跑数值不同——偶发漏计不是“正常”。
- `RACE_FIXED`：`lost=0`，连续多轮都成立。
- 逻辑分析仪可见 1 kHz SysTick 脉冲；临界区内异常会被推迟，但不会丢失。

## 关键点

- 64 位 `++` 是“读低 32 位 → 读高 32 位 → 加 → 写低 → 写高”，SysTick 异常插在中间就丢更新。
- `volatile` 只防止编译器缓存，不提供原子性。
- 临界区要短：本 demo 只包住 `g_counter64++`，不包 `printf`、不包 `HAL_Delay`。
- 用 `__get_PRIMASK()` 保存/恢复，避免破坏调用者已关中断的状态；RTOS 中改用 `taskENTER_CRITICAL/taskEXIT_CRITICAL`。
