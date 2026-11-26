# demo-03-serial（核验 3）

## 目标

- USART1 配置 115200 8N1，PA9 TX / PA10 RX。
- 重定向 newlib `printf` 到 USART1（`_write`），串口输出 `Hello, 20230001`。
- 用 Wokwi 串口监视器与 `wokwi-cli --serial-log-file` 两种方式拿到日志。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| UART TX | PA9 | 串口监视器 RX |
| UART RX | PA10 | 串口监视器 TX |

## 编译

```bash
cd demos/demo-03-serial
pio run
```

## 仿真

VS Code 打开本目录，`F1` → `Wokwi: Start Simulator`。

CLI 方式：

```bash
wokwi-cli . --timeout 20000 --serial-log-file serial.log
cat serial.log
```

## 验收现象

- 启动打印：

```
[demo-03] USART1 ready @ 115200 8N1
[demo-03] SystemCoreClock = 8000000 Hz
[demo-03] Hello, 20230001  n=0  tick=0 ms
[demo-03] Hello, 20230001  n=1  tick=1000 ms
...
```

- `serial.log` 与串口监视器内容一致。
- 区分启动信息与每秒业务数据；`serial.log` 不提交版本库。

## 关键点

- newlib 的 `printf` 最终调用 `_write`，在其中调用 `HAL_UART_Transmit` 即可重定向；不需要 `fputc` 的 `__io_putchar`（GCC toolchain）。
- `printf` 是阻塞发送，不能在 ISR 中使用。
- 仿真串口不丢数据，不代表真实链路不丢；真实链路需要协议与缓冲。
