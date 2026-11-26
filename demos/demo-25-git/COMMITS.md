# 建议的提交脉络

1. `demo: 02/03 skeleton and template`
   - `.gitignore`
   - `README.md`
   - `demos/_template/`
   - `demos/demo-02-blink/`
   - `demos/demo-03-serial/`

2. `demo: 18 protocol parser and 24 CI automation`
   - `demos/demo-18-protocol/`
   - `demos/demo-24-ci/`
   - `.github/workflows/ci.yml`

3. `demo: 19/23 sensor and layered application`
   - `demos/demo-19-mpu6050/`
   - `demos/demo-23-layered/`

4. `demo: 25 git template and remaining demos`
   - `demos/demo-25-git/`
   - 其余 `demos/demo-*`

每条 commit 都应满足：单独 checkout 后能 `pio run`，或至少不破坏已有 demo 的构建。

推荐的检查：

```bash
git status
git log --oneline --stat
git ls-files | grep -E '\.(bin|elf|map|log)$'   # 应为空
git ls-files | grep -E '(^|/)\.pio/'            # 应为空
```
