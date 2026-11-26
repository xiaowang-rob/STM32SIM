#!/usr/bin/env bash
# demo-25 的 Git 验收检查：检查提交历史、忽略规则与工作区状态。
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

if [ ! -d .git ]; then
    echo "FAIL: $ROOT 不是 Git 仓库" >&2
    exit 1
fi

COUNT="$(git rev-list --count HEAD)"
if [ "$COUNT" -lt 3 ]; then
    echo "FAIL: 只有 $COUNT 次提交，至少需要 3 次" >&2
    exit 1
fi
echo "OK: commits=$COUNT"

# demo-08 的 launch.json 是故意保留的调试模板，其余本机构建/配置文件不应入库
BAD="$(git ls-files \
    | grep -vE '^demos/demo-08-debug/\.vscode/launch\.json$' \
    | grep -E '(^|/)\.pio/|(^|/)\.vscode/(launch\.json|c_cpp_properties\.json)$|(^|/)(serial\.log|wokwi\.vcd)$|\.(bin|elf|map)$' \
    || true)"

if [ -n "$BAD" ]; then
    echo "FAIL: 以下构建产物/本机配置被 Git 跟踪：" >&2
    echo "$BAD" >&2
    exit 1
fi
echo "OK: no build artifacts tracked"

if [ -n "$(git status --porcelain)" ]; then
    echo "FAIL: 工作区不干净，请先提交或还原：" >&2
    git status --short >&2
    exit 1
fi
echo "OK: worktree clean"

echo
git log --oneline --decorate -8
echo
echo "PASS: demo-25 Git checks"
