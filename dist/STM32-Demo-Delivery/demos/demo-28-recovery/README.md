# demo-28-recovery（核验 28）

## 目标

系统级故障演练与降级恢复，三个场景都有日志证据：

1. **I2C 断线**：删除 diagram 中 MPU6050 的 SDA 连线 → 连续 3 次读失败 → `sensor lost`，每秒重连；接回后 `sensor recovered`。
2. **参数保持**：参数存 Flash 最后一页，含 magic/version/len/value/boot_count/CRC32；非法则回退默认值并重写。
3. **WWDG 复位**：加 `-DWWDG_FAULT`，运行 5 s 后停止喂狗，约 262 ms 后复位；复位后打印 WWDG 复位源并继续运行。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| I2C SCL / SDA | PB6 / PB7 | MPU6050 |
| 电源 | 3.3 V / GND | MPU6050 |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-28-recovery
pio run
```

WWDG 复位演练：

```ini
build_flags = -DWWDG_FAULT
```

## 验收现象

- 正常：每秒 `sensor=OK ax=...`，`params=1000`，`boot=...`。
- 删除 SDA：`sensor lost`，`errors` 增长；接回后 1 s 内 `sensor recovered`，`reconnects` 增加。
- 参数非法（`PARAM_INJECT_BAD` 或改版本号）：启动打印 `params valid=0` 并回退默认值。
- `WWDG_FAULT`：约 5.26 s 后串口重启，打印 `RCC->CSR=... WWDG`，参数与 boot_count 保留，系统继续运行。

> 仿真限制：Wokwi 关闭/重启仿真时可能重新加载固件镜像，Flash 写不一定跨重启保留；同一仿真会话中的 WWDG 复位会保留 Flash。README 已按实际行为描述，真实板以 Flash 为准。

## 关键点

- 故障检测点、恢复策略、用户可见表现要一一对应：I2C 错误计数 → DeInit/Init → `lost/recovered` 日志。
- 参数校验顺序：magic → version → len → CRC；非法回退默认值，不把未校验参数当真。
- 喂狗放在主循环，不放在最高优先级空转任务；临界区里不喂狗。
- WWDG 是窗口看门狗，喂狗周期 200 ms，超时约 262 ms，窗口约 131~262 ms。
