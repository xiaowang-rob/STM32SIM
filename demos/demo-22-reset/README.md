# demo-22-reset（核验 22）

## 目标

- 读取 `RCC->CSR`，打印复位源（POR/PIN/SOFT/IWDG/WWDG），然后清除标志。
- 参数区放在 Flash 最后一页 `0x0800FC00`，结构含 magic、version、len、value、boot_count、CRC32。
- 启动时校验版本与 CRC，非法则回退默认值并重写。
- 首次启动写入 `boot_count=1` 后停止喂 WWDG，触发复位；复位后打印 WWDG 复位源、参数仍保持，系统继续运行。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-22-reset
pio run
```

打开 Wokwi，观察第一次启动 → WWDG 复位 → 第二次启动的完整过程。

验证非法参数回退：

```ini
build_flags = -DPARAM_INJECT_BAD
```

## 验收现象

1. 第一次启动：
   - 打印 `RCC->CSR`（POR/PIN）。
   - 参数无效或 `boot_count=0`，打印 `first boot`，写入 Flash。
   - 启动 WWDG，喂一次后停止，约 262 ms 后复位。
2. 第二次启动：
   - 打印 `reset source: WWDG`。
   - 参数 `valid=1`、`value=1000`、`boot_count=1`。
   - 打印 `recovered after reset`，LED 以 1 Hz 闪烁，不再复位。
3. `PARAM_INJECT_BAD`：每次启动都检测到 CRC/魔数错误，回退默认值并重写。

## 关键点

- 复位源标志是“或”关系，读完后必须写 1 清除，否则下一次启动会误判。
- 参数校验顺序：magic → version → len → CRC；CRC 覆盖结构体前 20 字节。
- Flash 擦写要解锁/加锁，按页擦除；写后回读 `memcmp` 校验。
- WWDG 是窗口看门狗：喂得太早也会复位；本 demo 等 200 ms 进入窗口后喂一次。
