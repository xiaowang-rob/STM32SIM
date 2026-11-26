# 交付说明（STM32 Demo）

本目录是《嵌入式系统》课程能力自查清单（Wokwi 仿真版）的配套 demo 交付包。

## 目录结构

```text
.
├── README.md                 # demo 索引、工具链与 Wokwi 限制
├── DELIVERY.md               # 本文件
├── package.sh                # 重新打包脚本
├── demos/                    # 28 个独立 PlatformIO 工程
│   ├── demo-02-blink/
│   ├── ...
│   └── demo-28-recovery/
├── reviewed-xlsx/            # 按学校复核意见修订的两份清单
│   ├── ...（Wokwi 仿真版）.xlsx
│   ├── ...（STM32F103C8T6 实物版）.xlsx
│   └── README.md
└── .github/workflows/ci.yml  # GitHub Actions 编译 + CLI 仿真示例
```

每个 `demos/demo-NN-*` 都是独立工程，包含：

```text
platformio.ini  wokwi.toml  diagram.json  src/main.c  include/main.h  README.md
```

## 快速开始

前置：VS Code + PlatformIO IDE + Wokwi for VS Code；建议把 PlatformIO 加入 PATH：

```bash
export PATH="$HOME/.platformio/penv/bin:$PATH"
pio --version
```

编译单个 demo：

```bash
cd demos/demo-02-blink
pio run
```

在 VS Code 中打开**该 demo 目录**，按 `F1` → `Wokwi: Start Simulator`。

一次编译全部：

```bash
cd "/path/to/STM32 Demo"
for d in demos/demo-*; do pio run -d "$d" || exit 1; done
```

## 验证状态

- 全量编译：`built 28 demos, fail=0`。
- `demo-26c`：实测 `g_edges=5707`、`g_freq=499`（PA6→PA0，500 Hz 方波）。
- `demo-26b`：PA1 按键 `move 400 / move -200 / stop` 已验证可用。
- `demo-16`：帧生成器输出 300 帧，解析 `frames_ok=300 crc_err=0 frame_err=0 lost=0`。
- `reviewed-xlsx`：LibreOffice 可打开，冻结窗格 C4，样式属性 0 差异，9 条必须改全部通过。
- 其余 demo 编译通过；Wokwi 行为仍需按各自 README 的验收现象实测。

## 重要限制

Wokwi Blue Pill 对 NVIC/TIM 中断投递和 FreeRTOS 的 SVC/PSP 支持不完整。为保证可执行：

- 05/06/07/08/12/13/14/15/17/18/19/26b/26c 使用轮询/SysTick/裸机等价实现；
- 15/16/17/26a/26b/26c 的 FreeRTOS 原版在各自 `freertos-reference/`，不作为默认构建；
- 仿真版 xlsx 的 B12/B22 已写入 Wokwi 兜底条款；
- 真实板仍应使用清单规定的 EXTI/TIM/FreeRTOS 机制。

尚未实测：demo-09 HardFault、demo-10 的 `FAULT_PRIO` 变体、demo-20 SD 卡、demo-21 HSE 72 MHz、demo-22/28 Flash 写与 WWDG。

## 清单替换

原目录 `/home/wxd/data/嵌入式系统能力自查` 在当前构建环境是只读的。交付包内是修订版，使用时复制：

```bash
cp reviewed-xlsx/*.xlsx "/目标目录/"
```

仿真版说明表 B12/B22 已说明 Wokwi 兜底口径。旧 `plan.md` 是历史草稿，不作为验收依据。

## 重新打包

```bash
./package.sh
```

生成 `STM32-Demo-交付包.zip`，自动排除 `.pio/`、`__pycache__/`、`*.vcd`、`serial.log`、`firmware.bin/elf/map`。
