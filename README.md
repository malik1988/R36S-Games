# R36S 本地 Ports 项目

为 R36S / ArkOS 掌机自研 PortMaster 游戏的项目仓库。采用**源码与制品分离**的结构：`src/` 是源码，`dist/ports/` 是可直接拷到掌机的最终制品（由脚本生成）。

## 子项目

| 项目 | 说明 | README |
|:---|:---|:---|
| [3D桌球](src/billiards3d/README.md) | 迷你 3D 台球，支持电脑对战、8/9 球与斯诺克 | [查看](src/billiards3d/README.md) |
| [五子棋](src/gomoku/README.md) | 15×15 棋盘，三档 AI 与双人同机 | [查看](src/gomoku/README.md) |
| [扑克牌桌](src/poker/README.md) | 斗地主 + 升级/80 分 | [查看](src/poker/README.md) |
| [背单词](src/wordpet/README.md) | 可编译词库插件的单词学习游戏 | [查看](src/wordpet/README.md) |
| [俄罗斯方块](src/tetris/README.md) | 完整 Tetris 玩法 + 2x 超采样抗锯齿 | [查看](src/tetris/README.md) |
| [GPK 解包工具](tools/gpk-unpack/README.md) | GPK 游戏包解包/校验工具 | [查看](tools/gpk-unpack/README.md) |

每个子项目都有独立的 README（介绍、操作、构建、截图），从这里点击即可进入。

## 目录结构

```
ports/                  仓库根
├── src/<game>/         游戏源码（CMakeLists/src/Dockerfile.cross/build-cross.sh）
│   ├── meta/           启动器 .sh + gameinfo.xml + port.json（制品元数据源）
│   └── assets/         封面 cover.png / 界面截图
├── dist/ports/         最终制品（整目录拷到掌机即作为 ports 根目录）
│   ├── *.sh            启动器（必须在根）
│   ├── <game>/         游戏数据目录（必须在根，含 *.aarch64）
│   ├── images/         封面
│   └── gamelist.xml    最终游戏列表（由脚本生成）
├── tools/gpk-unpack/   GPK 解包工具（Dockerfile + entrypoint，二进制不入库）
├── scripts/            构建 / 打包 / 生成列表 / 校验脚本
└── docs/               构建与部署说明
```

> **硬性约束**：EmulationStation 只识别「启动器 `.sh` 在 ports 根目录 + 游戏数据目录在根目录」的布局。`dist/ports/` 完整保持这一布局，不要改变其层级。

## 构建与部署

```bash
# Linux / Docker（交叉编译 aarch64，产出掌机可执行程序）
bash scripts/build-all.sh

# Windows 本机（Visual Studio + vcpkg，产出 .exe，便于调试/截图）
bash scripts/build-windows.sh

# 组装制品 + 生成 gamelist.xml + 校验
bash scripts/package.sh
bash scripts/verify.sh
```

把 `dist/ports/` 整个目录复制到 SD 卡的 `ports`（或掌机的 `roms/ports`）即可。中文启动器强制 LF 行尾并带 shebang。

## 新增游戏

1. 在 `src/` 下新建 `<game>/`，放入 `CMakeLists.txt`、`src/`、`Dockerfile.cross`、`build-cross.sh`、`toolchain-aarch64.cmake`、`vcpkg.json`，并写自己的 `README.md`。
2. 建 `meta/`：启动器 `.sh`（`GAMEDIR` 用 `$(dirname BASH_SOURCE)/<game>` 兜底）、`gameinfo.xml`、`port.json`。
3. 建 `assets/`：放入 `cover.png`。
4. 跑 `build-all.sh && package.sh && verify.sh`，新游戏自动出现在 `dist/ports/` 和 gamelist 中。

## 通用约定

- `.gitattributes` 强制 `*.sh` 为 LF 行尾，避免 Windows 检出后 CRLF 导致掌机无法启动。
- `dist/ports/`、`build*/`、`build-windows/`、`tmp/`、`*.aarch64` 均为可重建产物，不入库。
- 构建细节与截图命令见 [docs/BUILD.md](docs/BUILD.md)。
