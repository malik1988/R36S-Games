# 构建与部署说明

## 前置条件

- Docker Desktop（或兼容的 Docker 引擎），用于 aarch64 交叉编译
- Git Bash / bash（Windows 上执行脚本）
- Python 3（生成 gamelist.xml）

## 流程

```bash
bash scripts/build-all.sh    # 1. 编译 src/* 下的游戏（产出 *.aarch64，不入库）
bash scripts/package.sh      # 2. 组装 dist/ports/ 并生成 gamelist.xml
bash scripts/verify.sh       # 3. 校验启动器、路径、封面
```

`build-all.sh` 会进入每个含 `build-cross.sh` 的源码目录执行编译（以该目录为 Docker 上下文，`ROOT=$(dirname "$0")` 保持有效）。

`package.sh` 会**清空重建** `dist/ports/`：

```
src/<game>/meta/<启动器>.sh          -> dist/ports/<启动器>.sh   (LF + shebang + 755)
src/<game>/<game>.aarch64            -> dist/ports/<game>/
src/<game>/meta/{gameinfo,port}.xml  -> dist/ports/<game>/
src/<game>/assets/*                  -> dist/ports/<game>/ 与 dist/ports/images/<启动器名>.png
src/*/meta/gameinfo.xml              -> dist/ports/gamelist.xml  (去重生成)
```

## 部署

把 `dist/ports/` **整个目录**复制到 SD 卡的 `ports`（或掌机的 `roms/ports`），覆盖前建议备份原 gamelist.xml。目录层级不能改：启动器 `.sh` 和数据目录必须在同一层（ports 根），否则 EmulationStation 看不到游戏。

## 新增游戏

见根目录 `README.md` 的「新增游戏」章节。若游戏没有二进制（如 tetris），`package.sh` 会跳过并提示先编译。
