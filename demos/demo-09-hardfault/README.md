# demo-09-hardfault（核验 9）

## 目标

- 故意访问非法地址，触发 BusFault 升级为 HardFault。
- 在 `HardFault_Handler` 中用 naked 汇编取 MSP/PSP，打印压栈帧的 PC/LR。
- 打印 CFSR、HFSR、BFAR、MMFAR，并用 `arm-none-eabi-addr2line` 把 PC 定位到源码行。

> 注意：清单原文示例的 `*(volatile uint32_t *)0x20000000 = 1;` 不会触发 HardFault——`0x20000000` 是 STM32F103 的 SRAM 起始地址。本 demo 改用未映射的 `0x30000000`，现象与定位流程一致。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| UART TX | PA9 | 串口监视器 RX |
| UART RX | PA10 | 串口监视器 TX |

## 编译与仿真

```bash
cd demos/demo-09-hardfault
pio run
```

`F1` → `Wokwi: Start Simulator`。启动 1 秒后写入非法地址。

## 验收现象

串口输出类似：

```
[demo-09] will write 0x30000000 in 1 s...
==============================
[fault] HardFault
[fault] PC=0x08000A2C LR=0x08000A1D xPSR=0x61000000 EXC_RETURN=0xFFFFFFF9
[fault] CFSR=0x00008200 HFSR=0x40000000 BFAR=0x30000000 MMFAR=0x00000000
[fault] PRECISERR: precise data bus error
[fault] BFARVALID: BFAR holds fault address
[fault] FORCED: escalated from configurable fault
[fault] addr2line -e .pio/build/bluepill_f103c8/firmware.elf 0x08000A2C
==============================
```

然后执行：

```bash
arm-none-eabi-addr2line -e .pio/build/bluepill_f103c8/firmware.elf -f -C 0x08000A2C
```

应定位到 `trigger_bad_write` 中的 `*p = 0xDEADBEEFUL;` 一行。

## 关键点

- 异常压栈帧：`frame[5]=LR`、`frame[6]=PC`、`frame[7]=xPSR`；`EXC_RETURN & 4` 选择 PSP。
- `PRECISERR` 表示精确总线错误，返回地址可信；`IMPRECISERR` 表示写缓冲导致 PC 不可信，需要结合 BFAR/反汇编。
- `BFARVALID` 时 `BFAR` 才是有效故障地址；不要无条件读 BFAR。
- 不要用“重新编译碰运气”或“加一行 print 就好了”代替根因分析。
