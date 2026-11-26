# demo-19-mpu6050（核验 19）

## 目标

- I2C1（PB6 SCL / PB7 SDA）读 MPU6050：`WHO_AM_I`（0x75）应为 `0x68`。
- 配置 100 Hz 采样，读加速度三轴、温度、陀螺三轴；串口 10 Hz 打印。
- NACK/超时重试 3 次，总线挂死时用 9 个 SCL 脉冲 + DeInit/Init 恢复。
- 断开 SDA 复现失败，接回后自动恢复上报。

## 接线

| 信号 | STM32 | MPU6050 |
| --- | --- | --- |
| SCL | PB6 | SCL |
| SDA | PB7 | SDA |
| 电源 | 3.3 V | VCC |
| 地 | GND | GND |

Wokwi 的 MPU6050 模块自带 I2C 上拉；真实模块通常也带 4.7 kΩ 上拉。

## 编译与仿真

```bash
cd demos/demo-19-mpu6050
pio run
```

打开 Wokwi，串口输出：

```
[demo-19] ax=0mg ay=0mg az=1000mg gx=0mdps gy=0mdps gz=0mdps temp=24.00C
```

在 Wokwi 中拖动 MPU6050 的加速度滑块，或删除 SDA 连线观察失败与恢复。

## 量程换算

- 加速度 ±2 g：`16384 LSB/g`，代码输出 mg：`raw * 1000 / 16384`。
- 陀螺 ±250 °/s：`131 LSB/(°/s)`，代码输出 0.001 °/s：`raw * 1000 / 131`。
- 温度：`raw / 340 + 36.53 °C`，代码用 `raw * 100 / 340 + 3653` 输出 0.01 °C。

## 验收现象

- 启动打印 `WHO_AM_I=0x68, sensor ready`。
- 串口每 100 ms 一行三轴数据；静止时 az ≈ 1000 mg，gx/gy/gz ≈ 0。
- 删除 SDA：连续 3 次读失败后打印 `sensor lost`，程序不卡死；1 Hz 重试。
- 接回 SDA：下一条打印 `sensor recovered`，数据恢复。

## 关键点

- HAL 的 7 位地址要左移：`0x68 << 1 = 0xD0`。
- I2C 是开漏总线，必须上拉；总线挂死时先发 SCL 脉冲释放从机，再 DeInit/Init。
- 不要死等 `HAL_OK`；超时后要有重试与降级。
- 不要在 I2C 回调里做耗时计算；本 demo 全部轮询，超时 20 ms。
