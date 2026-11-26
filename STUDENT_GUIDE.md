# 学生使用说明

## 这个仓库是什么

这是《嵌入式系统》能力自查的 28 个 Wokwi 仿真 demo，按核验编号组织。仓库只提供可运行的工程和复现说明；能力自查表由课程另行发放。

每个 `demos/demo-NN-*` 都是独立的 PlatformIO 工程，可以单独打开、编译、仿真：

```text
platformio.ini   wokwi.toml   diagram.json
src/main.c       include/main.h       README.md
```

## 一次完整的自查流程

1. 在自查表里选定要做的核验项，对照根 `README.md` 的索引找到 demo。
2. 读该 demo 的 `README.md`：目标、接线、编译命令、仿真步骤、验收现象。
3. 在 VS Code 中**打开该 demo 目录**（不是仓库根目录），编译：

   ```bash
   export PATH="$HOME/.platformio/penv/bin:$PATH"
   pio run
   ```

4. 按 `F1` → `Wokwi: Start Simulator`，或使用 Wokwi 扩展的启动按钮。
5. 按 README 操作，记录证据，填回自查表。
6. 代码/接线有改动时，保留能复现的最小提交，不要提交构建产物。

## 每个 demo 建议留什么证据

| 类型 | 证据 |
| --- | --- |
| 编译/工程 | `pio run` 的 SUCCESS、`firmware.bin` 路径、`platformio.ini` |
| 串口/协议 | 串口日志、帧解析脚本输出、CRC/丢帧统计 |
| GPIO/定时器 | Wokwi 逻辑分析仪截图、频率/占空比读数 |
| 调试/故障 | GDB 断点/Watch 截图、HardFault 寄存器、`addr2line` |
| RTOS/并发 | 任务表、栈水位、队列计数、临界区前后对比 |
| 总线/外设 | I2C/SPI 时序截图、WHO_AM_I、CSD/CID、扇区校验 |
| 工程化 | `git log`、CI 运行结果、build/sim 脚本输出 |

具体判据以每个 demo 的 README 和课程自查表为准。

## Wokwi 限制与兜底实现

Wokwi Blue Pill 对 NVIC/TIM 中断投递和 FreeRTOS 的 SVC/PSP 首次任务启动支持不完整。为保证仿真能跑：

- 05/06/07/08/12/13/14/15/17/18/19/26b/26c 使用轮询、SysTick 或裸机等价实现；
- 15/16/17/26a/26b/26c 的 FreeRTOS 原版在各自 `freertos-reference/`，不作为默认构建；
- demo 的 README 会注明“Wokwi 兜底”还是“真实板机制”；
- 真实板仍应按课程要求使用 EXTI/TIM/FreeRTOS 机制。

如果你在 Wokwi 中看到中断不触发、任务不启动，先看该 demo README 的说明，不要直接判定代码错误。

## Git demo（demo-25）

demo-25 直接使用本仓库的 Git 历史，不创建嵌套仓库。克隆仓库后运行：

```bash
bash demos/demo-25-git/check-git.sh
```

它会检查提交数、构建产物是否被跟踪、工作区是否干净，并打印 `git log`。压缩包不含 `.git`，所以 demo-25 的检查请在 `git clone` 后的仓库里做。

## 常见问题

**`pio: 未找到命令`**

```bash
export PATH="$HOME/.platformio/penv/bin:$PATH"
```

**Wokwi 面板空白/卡住**

先停止仿真，`Developer: Reload Window`，再启动；只打开单个 demo 目录，避免根目录多工程干扰。

**串口输入没反应**

先在 demo README 确认是 `Wokwi Terminal` 还是 Serial Monitor 输入框；输入前等启动信息打印完。部分 demo 提供 PA1 按键兜底（按 Wokwi 键盘 `b`）。

**逻辑分析仪没有波形**

确认 `diagram.json` 的通道名与引脚对应，且仿真已运行；部分 demo 需要先发送命令或按键启动。

## 提交作业时不要提交

```text
.pio/           构建缓存
*.bin *.elf *.map
serial.log      wokwi.vcd
dist/ *.zip
根目录 .vscode/launch.json、c_cpp_properties.json
WOKWI_CLI_TOKEN / wok_
```

仓库根 `.gitignore` 已覆盖这些规则；提交前运行 `git status`，只提交源码、配置、README 和必要证据。
