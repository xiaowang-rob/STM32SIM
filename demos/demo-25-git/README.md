# demo-25-git（核验 25）

> 本 demo 直接使用课程仓库自身的 Git 历史，**不再创建嵌套仓库**，也不再运行 `setup-history.sh`。原脚本已改为 `check-git.sh`，用于验收当前仓库。

## 目标

- 用 `.gitignore` 排除构建产物与本地配置，保留可复现的源文件。
- 仓库有至少 3 次提交，提交信息能看出开发/交付脉络。
- README 记录工具链版本、`pio run` 与仿真步骤、接线、关键 commit 短 hash。
- 不提交 token、`.pio/`、`*.bin`、`*.elf`、`serial.log`。

## 当前仓库历史

执行 `git log --oneline --decorate` 可看到：

| 短 hash | 提交信息 | 主要内容 |
| --- | --- | --- |
| `2d1caee` | `first commit` | 初始提交：28 个 demo、`docs/`、README 与模板 |
| `fad8c69` | `first commit` | 初始化阶段的复核清单清理（历史遗留 message） |
| `0affbcd` | `chore: 整理交付仓库结构并加入复核清单` | 移除 `dist/`、根目录重复工程；加入 `.gitignore` / `.gitattributes` |
| `0ae98ac` | `docs: 将复核清单移动到 docs 并纳入版本管理` | 复核版 xlsx 统一到 `docs/` |
| 本次提交 | `demo: 25 使用实际仓库历史并加入 Git 检查脚本` | 本 README、`check-git.sh` |

> 前两条 `first commit` 是仓库初始化阶段的遗留 message；从 `0affbcd` 起已按“范围 + 动作”书写。后续提交不要使用 `update`、`fix` 这类空泛描述。

## 检查脚本

```bash
cd "/path/to/STM32 Demo"
bash demos/demo-25-git/check-git.sh
```

脚本检查：

- 提交数 ≥ 3；
- 未被 Git 跟踪的 `.pio/`、`*.bin`、`*.elf`、`*.map`、`serial.log`、`wokwi.vcd`；
- 工作区干净；
- 打印最近 8 条提交。

预期输出包含：

```text
OK: commits=...
OK: no build artifacts tracked
OK: worktree clean
PASS: demo-25 Git checks
```

## 必须提交 / 不能提交

| 提交 | 原因 |
| --- | --- |
| `platformio.ini` | 构建入口，固定 board/framework |
| `wokwi.toml` | 仿真固件路径与 GDB 端口 |
| `diagram.json` | 电路连线，打开即可仿真 |
| `src/`、`include/`、`lib/` | 源码 |
| `.gitignore`、`README.md` | 复现说明 |
| `demos/demo-08-debug/.vscode/launch.json` | 唯一保留的调试模板，路径可移植 |

| 不提交 | 原因 |
| --- | --- |
| `.pio/` | 本机构建缓存，跨机器无效 |
| `*.bin`、`*.elf`、`*.map` | 构建产物，可由源码重建 |
| 根目录 `.vscode/launch.json`、`c_cpp_properties.json`、`ipch/` | 本机路径相关 |
| `serial.log`、`wokwi.vcd` | 运行证据，体积大且可重新生成 |
| `dist/`、`*.zip` | 本地交付包，不入库 |
| `WOKWI_CLI_TOKEN`、`wok_...` | 凭证，泄露需立即轮换 |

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

## 验收现象

- `check-git.sh` 输出 `PASS`。
- `git log --oneline` 至少 3 条，能看出从初始提交 → 结构整理 → 文档归档 → demo-25 检查的脉络。
- `git status` 干净；`.pio/`、`serial.log`、`*.bin` 未被跟踪。
- 在另一台机器 clone 后按 README 能 `pio run` 并复现串口输出 `[demo-25] USART1 ready @ 115200 8N1`。

## 关键点

- 本 demo 不再生成嵌套 `.git`；一个仓库只保留根 `.git`，避免 submodule/gitlink 混乱。
- commit 按“可独立理解的最小变更”切分；不要把 28 个 demo 塞进一个 commit。
- 不提交构建产物；用 `.gitignore` + `check-git.sh` 双重兜底。
- token 只放环境变量或 GitHub Secret。
