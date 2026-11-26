# demo-24-ci（核验 24）

## 目标

- 不用 IDE 完成“改代码 → `pio run` → 仿真 → 看日志”。
- 提供 `build.sh` / `sim.sh`（以及 Windows 的 `.bat`）。
- `sim.sh` 调 `wokwi-cli . --timeout 20000 --serial-log-file serial.log --expect-text "Hello"` 做冒烟断言。
- GitHub Actions 用 PlatformIO 官方流程编译；Wokwi CLI token 放仓库 Secret。

## 接线

| 信号 | STM32 | 部件 |
| --- | --- | --- |
| UART TX | PA9 | 串口监视器 RX |
| UART RX | PA10 | 串口监视器 TX |

## 命令

```bash
cd demos/demo-24-ci
./build.sh
WOKWI_CLI_TOKEN=wok_xxx ./sim.sh
```

Windows：

```bat
build.bat
set WOKWI_CLI_TOKEN=wok_xxx
sim.bat
```

## GitHub Actions

仓库根 `.github/workflows/ci.yml` 已配置：

1. `pip install platformio`
2. `pio run -d demos/demo-24-ci`
3. 若配置了 `WOKWI_CLI_TOKEN` Secret：下载 `wokwi-cli`，运行 `--expect-text "Hello"`。

在 GitHub 仓库 Settings → Secrets and variables → Actions 中添加 `WOKWI_CLI_TOKEN`。token 以 `wok_` 开头，只放 Secret，不写入任何文件。

## 验收现象

- `build.sh` 无 IDE 编译成功。
- `sim.sh` 退出码 0，`serial.log` 含 `Hello, 20230001`。
- GitHub Actions 编译 job 绿色；配置 token 后仿真 job 也绿色。
- 删除 `Hello` 输出后 `--expect-text` 失败，CI 变红——冒烟断言有效。

## 关键点

- `--expect-text` 是退出码断言，不是“看一眼日志”。
- `serial.log`、`.pio/`、`*.bin`、`*.elf` 不提交。
- token 泄露后立即在 Wokwi 控制台轮换。
- 脚本用 `set -euo pipefail`，任何一步失败都要让 CI 失败。
