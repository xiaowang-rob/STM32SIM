#!/usr/bin/env bash
# 构建 demo-24（不依赖 IDE）
set -euo pipefail
cd "$(dirname "$0")"
pio run
