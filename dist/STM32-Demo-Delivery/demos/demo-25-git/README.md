# demo-25-git（核验 25）

## 目标

- 用 `.gitignore` 排除构建产物与本地配置，保留可复现的源文件。
- 用至少 3 次有意义的 commit 形成开发脉络（骨架 / 协议 / 传感器 + README）。
- README 记录工具链版本、`pio run` 与仿真步骤、接线、关键 commit 短 hash。
- 不提交 token、`.pio/`、`*.bin`、`*.elf`、`serial.log`。

## 必须提交 / 不能提交

| 提交 | 原因 |
| --- | --- |
| `platformio.ini` | 构建入口，固定 board/framework |
| `wokwi.toml` | 仿真固件路径与 GDB 端口 |
| `diagram.json` | 电路连线，打开即可仿真 |
| `src/`、`include/`、`lib/` | 源码 |
| `.gitignore`、`README.md` | 复现说明 |

| 不提交 | 原因 |
| --- | --- |
| `.pio/` | 本机构建缓存，跨机器无效 |
| `*.bin`、`*.elf`、`*.map` | 构建产物，可由源码重建 |
| `.vscode/launch.json`、`c_cpp_properties.json`、`ipch/` | 本机路径相关 |
| `serial.log`、`wokwi.vcd` | 运行证据，体积大且可重新生成 |
| `WOKWI_CLI_TOKEN`、`wok_...` | 凭证，泄露需立即轮换 |

## 初始化提交历史

当前工作区未初始化 git。在仓库根执行：

```bash
bash demos/demo-25-git/setup-history.sh
git log --oneline
```

脚本会按“骨架 → 协议/CI → 传感器/分层 → 完整 demo”四次提交。也可以按 `COMMITS.md` 手动执行。

## 工具链版本

- PlatformIO Core 6.2.0，`platform = ststm32`，`framework = stm32cube`
- `arm-none-eabi-gcc 7.2.1`（PlatformIO `toolchain-gccarmnoneeabi`）
- Wokwi for VS Code 4.x；`wokwi-cli` 0.29.x
- Python 3.10+（协议日志解析）
- git 2.40+

## 构建与仿真

```bash
cd demos/demo-25-git
pio run
# VS Code：F1 -> Wokwi: Start Simulator
# CLI：wokwi-cli . --timeout 20000 --serial-log-file serial.log
```

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| UART TX | PA9 | 串口监视器 RX |
| UART RX | PA10 | 串口监视器 TX |

## 关键 commit

| 短 hash | 内容 |
| --- | --- |
| `<hash1>` | 骨架、模板、`.gitignore`、demo-02/03 |
| `<hash2>` | 协议解析与 CI 自动化（demo-18/24） |
| `<hash3>` | 传感器、分层工程与 Git 模板（demo-19/23/25） |
| `<hash4>` | 其余 demo 与 README 索引 |

> 运行 `setup-history.sh` 后，把实际短 hash 填回本表。

## 验收现象

- `git log --oneline` 至少 3 条，message 能看出开发脉络，不出现 `update`、`fix` 这类空泛描述。
- `git status` 干净；`.pio/`、`serial.log`、`*.bin` 未被跟踪。
- 在另一台机器 clone 后按 README 能 `pio run` 并复现仿真。

## 关键点

- commit 按“可独立理解的最小变更”切分，不要把 28 个 demo 塞进一个 commit。
- README 要写“怎么跑”和“看到什么”，不能只写“运行即可”。
- token 只放环境变量或 GitHub Secret。
