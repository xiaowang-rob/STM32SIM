# demo-02-blink（核验 1-2）

## 目标

- 用 PlatformIO + Wokwi 跑通最小工程。
- 理解 `platformio.ini` 的 `platform / board / framework` 与构建产物 `.bin` / `.elf`。
- PC13 板载 LED 以 1 Hz 闪烁（低电平点亮）。

## 电路

`diagram.json` 只包含 `board-stm32-bluepill`，无需外部接线；PC13 已板载 LED。

## 编译

```bash
cd demos/demo-02-blink
pio run
```

产物：
- `.pio/build/bluepill_f103c8/firmware.bin`：烧录镜像。
- `.pio/build/bluepill_f103c8/firmware.elf`：带符号，供 GDB / 反汇编使用。

## 仿真

VS Code 打开本目录，`F1` → `Wokwi: Start Simulator`。

## 验收现象

- 编译成功，无 warning 视为佳。
- 仿真中 Blue Pill 的 PC13 LED 以 1 Hz 闪烁。
- 修改 `HAL_Delay(1000)` 为 `200`，重新 `pio run` 后 Wokwi 自动重载，闪烁变快。

## 关键点

- 系统时钟使用 HSI 8 MHz，`SystemCoreClock` 手动同步为 8000000，保证 `HAL_Delay` 准确。
- `.pio/` 是构建缓存，不提交版本库。
