# demo-13-dwt（核验 13）

## 目标

- 打开 `DWT->CYCCNT`，测量直接函数调用与多一层 HAL 风格转发的周期数。
- 对比两种写法：
  - 默认：主循环记录 CYCCNT，调用 `measure_body()`，函数第一行读 CYCCNT。
  - `-DMEASURE_HAL`：多经过一层 `hal_forward()`，对比中间层开销。
- 输出 min / avg / max（周期），并换算为 ns；总结多一层转发相对直接调用的额外开销。
- 第三种 FreeRTOS `xQueueSendFromISR` 的测量见 `demo-15-rtos`。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 测量探针 | PA1 | 逻辑分析仪 D0（主循环拉高，measure_body 拉低） |
| 测量翻转 | PA2 | 逻辑分析仪 D1 |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-13-dwt
pio run
```

对比 HAL 回调：

```ini
build_flags = -DMEASURE_HAL
```

打开 Wokwi，串口每 100 次测量输出一行统计。

## 验收现象

- 默认模式：min/avg/max 为几十个周期（8 MHz 下约几 µs）。
- `MEASURE_HAL`：avg 明显大于裸机模式，差值即 HAL 分发层的函数调用开销。
- 逻辑分析仪上 PA1 高电平宽度对应“记录起点 → measure_body 第一行”；PA2 每次翻转一次。
- 多次测量取统计值，单次值不作为结论。

## 关键点

- `DWT->CYCCNT` 是 32 位周期计数器，8 MHz 下约 536 s 回绕一次；测量区间远小于回绕。
- 函数调用延迟组成：调用指令 + prologue + 第一条用户指令；真实中断还包括硬件压栈与取向量。
- 调试器断点会冻结内核并显著改变测量结果；测延迟时不要下断点。
- 不要在测量函数里 `printf`；本 demo 只在主循环打印统计。
