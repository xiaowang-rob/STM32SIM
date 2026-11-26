# demo-20-sdcard（核验 20）

## 目标

- SPI1（PA4 CS / PA5 SCK / PA6 MISO / PA7 MOSI）以 Mode 0 驱动 microSD。
- 完成 SD 卡 SPI 初始化（CMD0/CMD8/ACMD41/CMD58），读 CSD/CID。
- 读扇区 0、写回同一扇区、再读校验 512 字节。
- 用逻辑分析仪核对 CPOL/CPHA 与 CS 时序（可选）。

## 接线

| 信号 | STM32 | microSD |
| --- | --- | --- |
| CS | PA4 | CS |
| SCK | PA5 | SCK |
| MISO | PA6 | DO |
| MOSI | PA7 | DI |
| 电源 | 3.3 V | VCC |
| 地 | GND | GND |

## SD 卡内容

Wokwi for VS Code 4.0+ 会从 `sdcard/` 目录加载卡内容；本 demo 提供 `sdcard/README.txt`。也可用：

```bash
wokwi-cli . --sdcard ./sdcard --timeout 30000
```

或传入 8 MB 镜像：

```bash
truncate -s 8M sd.img
wokwi-cli . --sdcard sd.img --timeout 30000
```

`sd.img` 不应提交到版本库。

## 编译与仿真

```bash
cd demos/demo-20-sdcard
pio run
```

打开 Wokwi，串口输出初始化、CSD/CID、扇区读写校验结果。

## 验收现象

- 串口打印 `card type=...`、`sector count=...`。
- `CSD` / `CID` 各 16 字节十六进制；容量与 8 MB 卡相符。
- 扇区 0 读、写回、再读校验通过，打印 `read/write verify OK (512 bytes)`。
- 若删掉 CS 连线，初始化返回错误码并每秒重试，程序不卡死。

## 关键点

- SPI 初始化阶段用低速（8 MHz / 256 ≈ 31 kHz），初始化完成后升到 2 MHz。
- CMD0/CMD8 需要正确 CRC；进入 SPI 模式后其他命令的 CRC 可忽略。
- SDSC 用字节地址，SDHC/SDXC 用块地址；用 CMD58 的 OCR.CCS 位区分。
- 写操作要检查数据响应 `xxx0 0101` 并等待 busy 结束；不能只看 CMD24 的响应。
