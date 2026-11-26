#!/usr/bin/env bash
# 编译 + Wokwi 仿真 + 串口冒烟断言
# 需要 WOKWI_CLI_TOKEN（wok_ 开头，不能提交到仓库）
set -euo pipefail
cd "$(dirname "$0")"

: "${WOKWI_CLI_TOKEN:?set WOKWI_CLI_TOKEN first (https://wokwi.com/dashboard/ci)}"

pio run
wokwi-cli . --timeout 20000 --serial-log-file serial.log --expect-text "Hello"
