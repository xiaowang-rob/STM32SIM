#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"

OUT="${1:-STM32-Demo-交付包.zip}"
rm -f "$OUT"

zip -r "$OUT" . \
  -x '.pio/*' \
  -x '*/.pio/*' \
  -x 'dist/*' \
  -x 'docs/*' \
  -x '*.zip' \
  -x '*__pycache__*' \
  -x '*.pyc' \
  -x '*.vcd' \
  -x '.git/*' \
  -x '*/.git/*' \
  -x '.codex/*' \
  -x '*/.codex/*' \
  -x '.agents/*' \
  -x '*/.agents/*' \
  -x '.reasonix/*' \
  -x '.~lock*' \
  -x 'serial.log' \
  -x '*.bin' \
  -x '*.elf' \
  -x '*.map'

echo "created: $OUT"
