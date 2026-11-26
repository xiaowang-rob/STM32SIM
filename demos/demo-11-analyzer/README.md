# demo-11-analyzer（核验 11）

## 目标

- USART1 发送单字节 `0x55`，用逻辑分析仪量波特率。
- I2C1 读 MPU6050 的 `WHO_AM_I`（寄存器 `0x75`，期望 `0x68`），测量从机地址与 ACK。
- 在 `diagram.json` 中断开 SDA 或删除 MPU6050，复现总线失败并观察重试/恢复。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| UART TX | PA9 | 串口监视器 RX、逻辑分析仪 D0 |
| I2C SCL | PB6 | MPU6050 SCL、逻辑分析仪 D1 |
| I2C SDA | PB7 | MPU6050 SDA、逻辑分析仪 D2 |
| 电源 | 3.3 V / GND | MPU6050 VCC / GND |

Wokwi 的 MPU6050 模块自带 I2C 上拉；真实模块通常也带 4.7 kΩ 上拉。

## 编译与仿真

```bash
cd demos/demo-11-analyzer
pio run
```

打开 Wokwi，逻辑分析仪通道名为 `PA9,PB6,PB7`。

## 验收现象

- 串口每 500 ms 打印 `WHO_AM_I=0x68 OK`。
- 逻辑分析仪上：
  - PA9 单字节 `0x55`：起始位 + 8 位数据（LSB first：1,0,1,0,1,0,1,0）+ 停止位；位宽 ≈ 8.68 µs（115200 bit/s）。
  - I2C：START 后地址字节 `0xD0`（写），ACK 为低；随后 `0x75`、重复 START、`0xD1`（读）、`0x68`、NACK、STOP。
- 删除 SDA 连线后，串口打印 `read failed`，`fail` 计数递增，程序不卡死。
- 重新接回 SDA 后，下一轮读取恢复 `OK`。

## 关键点

- HAL 的 7 位地址要左移一位：0x68 << 1 = 0xD0。
- I2C 是开漏总线，必须由上拉拉高；没有上拉时 SCL/SDA 无法释放为高。
- 不要在 I2C 回调里做耗时计算；本 demo 全部轮询，超时 20 ms。
- 总线挂死时可用 `HAL_I2C_DeInit/Init` 或手动 9 个 SCL 脉冲恢复；不要无限等待 `HAL_OK`。
