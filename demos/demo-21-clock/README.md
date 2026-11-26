# demo-21-clock（核验 21）

## 目标

- 从 HSI 8 MHz 切换到 PLL 72 MHz（HSE 8 MHz × 9）。
- 若 Wokwi/硬件 HSE 未起振，回退 HSI/2 × 16 = 64 MHz，并在串口明确打印。
- 用 DWT 在同一段循环上测 8 MHz 与 72 MHz 的周期数与换算时间，验证倍频生效。
- 读 `RCC->CFGR` 与 `SystemCoreClock` 确认实际频率，并解释 APB1/APB2 分频。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| 串口 | PA9 / PA10 | 串口监视器 RX / TX |

## 编译与仿真

```bash
cd demos/demo-21-clock
pio run
```

打开 Wokwi，串口输出：

```
[demo-21] before: SystemCoreClock=8000000 Hz RCC->CFGR=0x00000000
[demo-21] 8 MHz : cycles=... time=... us
[demo-21] HSE ready, PLL = 8 MHz x 9 = 72 MHz
[demo-21] after : SystemCoreClock=72000000 Hz RCC->CFGR=... PLLMUL=9
[demo-21] 72 MHz : cycles=... time=... us
```

## 验收现象

- 切换后 `SystemCoreClock=72000000`，`RCC->CFGR` 的 SWS 字段为 PLL。
- 同一段循环的周期数接近，换算时间约为 8 MHz 的 1/9。
- 切换后串口不乱码（重新初始化 USART1 的 BRR），`HAL_Delay` 仍为 500 ms（重新配置 SysTick）。
- PC13 以 1 Hz 闪烁。

## 关键点

- 72 MHz 需要 Flash 2 等待周期（`FLASH_ACR_LATENCY_2`），否则取指出错。
- APB1 最大 36 MHz，必须 `PPRE1=DIV2`；APB2 可 72 MHz。
- 切换时钟后要重算 SysTick 重载与 USART BRR，否则延时和波特率都会错。
- HSI/2 × 16 只能到 64 MHz；72 MHz 必须用 HSE（或 HSI + PLL 的其他组合在 F103 上不可达）。
