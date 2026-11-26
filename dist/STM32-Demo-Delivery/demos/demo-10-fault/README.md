# demo-10-fault（核验 10）

## 目标

用三个编译期宏注入三类典型故障，并记录“现象—定位—根因—修复—验证”：

| 宏 | 故障 | 现象 | 定位路径 | 修复 |
| --- | --- | --- | --- | --- |
| `FAULT_CLOCK` | 配置 PA2 前关闭 GPIOA 时钟 | PC13 闪，PA2 LED 不亮，串口无输出 | 先查 `RCC->APB2ENR` 的 IOPAEN，再查 GPIO 配置 | 重新 `__HAL_RCC_GPIOA_CLK_ENABLE()` |
| `FAULT_STACK` | 256 B 局部数组 + 200 层递归（1 KB 栈） | PC13 停止闪烁，HardFault | GDB 看 SP/调用栈，`.map` 看栈大小 | 减小局部数组/递归深度，增大 `_Min_Stack_Size` |
| `FAULT_PRIO` | TIM2/TIM3 同为抢占优先级 3 | TIM2 忙等 2 ms 期间 TIM3 无法打断，PA3 边沿被推迟 | 逻辑分析仪测 PA3 相对 TIM2 脉冲的延迟 | 加 `-DFAULT_PRIO_FIXED`，TIM3 设为抢占 1 |

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 故障 LED | PA2 | 220 Ω → LED → GND |
| TIM3 观测 | PA3 | 逻辑分析仪 D1 |
| 逻辑分析仪 | PA2 / PA3 / GND | D0 / D1 / GND |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 切换故障

`platformio.ini` 默认：

```ini
build_flags = -DFAULT_CLOCK
```

改成下面之一后重新 `pio run`：

```ini
build_flags = -DFAULT_STACK
build_flags = -DFAULT_PRIO
build_flags = -DFAULT_PRIO -DFAULT_PRIO_FIXED
```

## 编译与仿真

```bash
cd demos/demo-10-fault
pio run
```

打开 Wokwi 观察现象；`FAULT_PRIO` 时看逻辑分析仪通道 `PA2,PA3`。

## 关键点

- 时钟故障优先查 `RCC->APB2ENR`，不要先怀疑代码逻辑。
- 栈溢出不是“玄学”：用 `-Wl,-Map=firmware.map` 看 `_Min_Stack_Size`、`__StackTop`，GDB 看 SP 是否越界。
- 相同抢占优先级的中断不能互相打断；数值越小优先级越高。子优先级只在同抢占级别内决定同时挂起时的顺序。
- 故障注入必须留下“修复后验证”的证据，不能以“改了就好了”作为根因。
