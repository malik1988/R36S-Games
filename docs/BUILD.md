# 构建与部署说明

## 前置条件

- Docker Desktop（或兼容的 Docker 引擎），用于 aarch64 交叉编译
- Git Bash / bash（Windows 上执行脚本）
- Python 3（生成 gamelist.xml）
- Windows 本机编译：Visual Studio（含 MSVC）+ CMake + vcpkg（见「Windows 本机编译」）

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

## Windows 本机编译（.exe）

用于桌面调试和生成界面截图（不产出掌机用的 aarch64 程序）。逻辑在 `scripts/build-windows.ps1`，`scripts/build-windows.cmd` 是封装入口：

- **双击 `scripts\build-windows.cmd`**：编译全部游戏，结束后窗口停住
- **把游戏文件夹（如 `src\tetris`）或项目根目录直接拖到 `build-windows.cmd` 上**：只编译对应游戏
- **命令行调用**：

```bat
scripts\build-windows.cmd                  :: 全部
scripts\build-windows.cmd tetris poker     :: 指定多个
scripts\build-windows.cmd -DryRun          :: 只打印命令
```

PowerShell 直接调用：`pwsh -File scripts\build-windows.ps1 tetris -DryRun`

脚本用 CMake + vcpkg（`vcpkg.json` 清单自动安装 SDL2），自动探测本机 Visual Studio（18 → `Visual Studio 18 2026`，17 → `Visual Studio 17 2022`）及其自带 CMake。可用环境变量覆盖：

| 变量 | 默认 | 说明 |
|:---|:---|:---|
| `VCPKG_ROOT` | 自动探测 `D:\Projects\vcpkg`、`C:\vcpkg`、`%USERPROFILE%\vcpkg` | vcpkg 目录 |
| `CMAKE` | PATH 或 VS 自带 CMake | cmake.exe 路径 |
| `CMAKE_GENERATOR` | 按已装 VS 自动选择 | 例如 `Visual Studio 18 2026` |
| `CMAKE_GENERATOR_PLATFORM` | `x64` | 目标架构 |
| `VCPKG_TARGET_TRIPLET` | `x64-windows` | vcpkg triplet |

产物在各游戏的 `build-windows/Release/*.exe`（该目录已 gitignore）。部分游戏支持 `--self-test` 与 `--snapshot` 生成截图，详见各子项目 README。

## 部署

把 `dist/ports/` **整个目录**复制到 SD 卡的 `ports`（或掌机的 `roms/ports`），覆盖前建议备份原 gamelist.xml。目录层级不能改：启动器 `.sh` 和数据目录必须在同一层（ports 根），否则 EmulationStation 看不到游戏。

## 新增游戏

见根目录 `README.md` 的「新增游戏」章节。若游戏还没有二进制，`package.sh` 会跳过并提示先编译（交叉编译用 `build-all.sh`，Windows 本机调试用 `build-windows.cmd`）。
