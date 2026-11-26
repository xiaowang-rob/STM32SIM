# demo-23-layered（核验 23）

## 目标

- 按 `src/`（app）、`lib/`（bsp 驱动）、`include/`（app 对外头文件）分层。
- 把 demo-18 的协议拆成 `app_protocol` + `bsp_uart`，把 demo-19 的传感器拆成 `app_sensor` + `bsp_i2c`。
- `main.c` 只做初始化与主循环调度，≤ 80 行。
- BSP 层不调用应用层；头文件之间不互相 include；全局变量不在头文件里定义。

## 依赖方向

```
src/main.c
  ├── app_protocol.c ──> lib/bsp_uart ──> HAL
  └── app_sensor.c   ──> lib/bsp_i2c  ──> HAL
```

- `app_*` 只依赖 BSP 接口，不直接操作寄存器。
- `bsp_*` 只依赖 HAL/CMSIS，不知道 `app_*` 的存在。
- `printf` 由 `bsp_uart.c` 的 `_write` 重定向到 USART1。

## 目录

```
demo-23-layered/
  include/
    app_protocol.h      # 50 Hz 帧协议接口
    app_sensor.h        # MPU6050 应用接口
    main.h              # 只声明 Error_Handler
  src/
    main.c              # 初始化 + 调度，≤ 80 行
    app_protocol.c      # 0xAA55 + CRC16
    app_sensor.c        # 100 Hz 采样、10 Hz 打印
  lib/
    bsp_uart/
      include/bsp_uart.h
      src/bsp_uart.c
    bsp_i2c/
      include/bsp_i2c.h
      src/bsp_i2c.c
```

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| I2C SCL/SDA | PB6 / PB7 | MPU6050 |
| UART | PA9 / PA10 | 串口监视器 |
| 电源 | 3.3 V / GND | MPU6050 |

## 编译与仿真

```bash
cd demos/demo-23-layered
pio run
wc -l src/main.c          # 应 ≤ 80
pio run -v | grep bsp_    # 应看到 bsp_uart.c / bsp_i2c.c 编译
```

打开 Wokwi：串口输出 1 秒一次的协议统计、10 Hz 三轴数据，全部是可读文本。默认不输出原始二进制帧，避免串口监视器出现“乱码”。

## 验收现象

- `pio run` 通过，`main.c` 行数 ≤ 80。
- 编译日志包含 `bsp_uart` 与 `bsp_i2c` 的 `.o`。
- 串口打印 `layered: main -> app -> bsp -> HAL`，协议统计每秒一次，传感器数据 10 Hz。
- 如果需要原始 `0xAA55` 二进制帧，在 `platformio.ini` 打开 `-DRAW_FRAMES`，再用 demo-18 的 Python 解析器查看。
- 删除 MPU6050 的 SDA：`sensor lost`，恢复后 `sensor recovered`。

## 关键点

- 头文件只放接口与宏，不放变量定义；需要共享状态时用 `static` 变量 + 访问函数。
- 头文件之间不互相 include，避免循环依赖；每个 `.c` 只 include 自己直接使用的接口。
- BSP 层不得反向调用 app 层，否则依赖方向被破坏、无法单独复用。
- `main.c` 只负责组装，业务逻辑在 app 层。
