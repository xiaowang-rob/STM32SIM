#!/usr/bin/env bash
# 在仓库根创建 4 次有意义的提交。
# 仅在当前目录不是 git 仓库时初始化；不会推送、不会修改全局 git 配置。
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

if [ ! -d .git ]; then
    git init
fi

GIT=(git -c user.name="embedded-course" -c user.email="embedded-course@example.com")

git add .gitignore README.md demos/_template demos/demo-02-blink demos/demo-03-serial
"${GIT[@]}" commit -m "demo: 02/03 skeleton, template and gitignore"

git add demos/demo-18-protocol demos/demo-24-ci .github
"${GIT[@]}" commit -m "demo: 18 protocol parser and 24 CI automation"

git add demos/demo-19-mpu6050 demos/demo-23-layered
"${GIT[@]}" commit -m "demo: 19/23 sensor and layered application"

git add -A
"${GIT[@]}" commit -m "demo: 25 git template and remaining demos"

echo
echo "git log --oneline:"
git log --oneline
