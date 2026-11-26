# demo-16-queue（核验 16）

> Wokwi 说明：Blue Pill 模拟器不能完成 FreeRTOS 的 SVC/PSP 启动，本 demo 默认使用**裸机实现**：主循环轮询 USART1 RXNE → 256 字节环形缓冲 → 状态机解析。FreeRTOS 原版在 `freertos-reference/`。

## 目标

- USART1（PA9/PA10）115200，主循环轮询 RXNE，逐字节写入环形缓冲（不依赖 NVIC）。
- 主循环用字节流状态机解析 `0xAA55 | len | cmd | payload | CRC16-Modbus`。
- 主循环每 10 ms 发一帧（100 帧/秒，共 6000 帧），diagram 中 PA9 与 PA10 短接形成回环。
- USART2（PA2 TX）作为调试口，每秒输出统计。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 回环 TX→RX | PA9 ↔ PA10 | diagram 中一根短接线 |
| 调试串口 | PA2 (USART2_TX) | 串口监视器 RX |

## 编译与仿真

```bash
cd demos/demo-16-queue
pio run
```

Wokwi 中运行 60 秒以上；也可以用 `wokwi-cli . --timeout 65000`。

PC 端自动注入（对应核验 16 的 CLI 方式）：

```bash
python3 tools/make_frames.py > frames.txt
wokwi-cli . --interactive < frames.txt
```

`tools/make_frames.py` 生成 300 帧 0xAA55 帧，帧序号连续；demo 的发送端默认也会自回环，两路数据都能被解析。

## 验收现象

- 每秒一行 `tx/rx/lost/crc_err/frame_err/overflow`；`tx` 与 `rx` 同步增长。
- 60 秒后输出 `DONE frames=6000 lost=0 crc_err=0 ...`。
- 把 `RX_RING_SIZE` 改小，可看到 `overflow` 增长，说明 ISR 到主循环的链路不能假设缓冲无限大。

## 协议

```text
0xAA 0x55 | len(1) | cmd(1) | payload(len) | CRC16-Modbus(2, little-endian)
CRC 覆盖 len/cmd/payload
payload[0..3] = 32 位帧序号（little-endian）
```

## 关键点

- 接收用轮询 RXNE + 环形缓冲，解析在主循环完成；不依赖 NVIC 中断。
- 环形缓冲单生产者/单消费者，索引 `volatile`；满时计数 `overflow`，不静默覆盖。
- 状态机处理半包/粘包；CRC 覆盖长度与命令。
- FreeRTOS 原版通过 `xQueueSendFromISR` → `xQueueReceive` 实现，见 `freertos-reference/main.c`。
