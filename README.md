# R36S 本地 Ports 项目

为 R36S / ArkOS 掌机自研 PortMaster 游戏的项目仓库。采用**源码与制品分离**的结构：源码在 `src/`，最终可部署制品由脚本生成到 `dist/ports/`。

## 目录结构

```
ports/                  仓库根
├── src/<game>/         游戏源码（自包含：CMakeLists/src/Dockerfile.cross/build-cross.sh）
│   ├── meta/           启动器 .sh + gameinfo.xml + port.json（制品元数据源）
│   └── assets/         封面 cover.png / screenshot.png
├── dist/ports/         最终制品（整目录拷到掌机即作为 ports 根目录）
│   ├── *.sh            启动器（必须在根）
│   ├── <game>/         游戏数据目录（必须在根，含 *.aarch64）
│   ├── images/         封面
│   └── gamelist.xml    最终游戏列表（由脚本生成）
├── tools/gpk-unpack/   GPK 解包工具（Dockerfile + entrypoint，二进制不入库）
├── scripts/            构建 / 打包 / 生成列表 / 校验脚本
└── docs/               说明文档
```

> **硬性约束**：EmulationStation 只识别「启动器 `.sh` 在 ports 根目录 + 游戏数据目录在根目录」的布局。`dist/ports/` 完整保持这一布局；不要改变其层级。

## 日常使用

```bash
# 1. 编译所有游戏（Docker + aarch64 交叉工具链，需要 Docker）
bash scripts/build-all.sh

# 2. 组装制品 + 生成 gamelist.xml
bash scripts/package.sh

# 3. 校验制品完整性
bash scripts/verify.sh
```

把 `dist/ports/` 整个目录复制到 SD 卡的 `ports`（或掌机的 `roms/ports`）即可。中文启动器已强制 LF 行尾并带 shebang。

## 新增游戏

1. 在 `src/` 下新建 `<game>/`，放入 `CMakeLists.txt`、`src/`、`Dockerfile.cross`、`build-cross.sh`、`toolchain-aarch64.cmake`、`vcpkg.json`。
2. 建 `meta/`：放入启动器 `.sh`（`GAMEDIR` 使用 `$(dirname BASH_SOURCE)/<game>` 兜底）、`gameinfo.xml`（含 `<path>./<启动器名>.sh</path>` 等条目）、`port.json`。
3. 建 `assets/`：放入 `cover.png`。
4. 跑 `build-all.sh && package.sh && verify.sh`，新游戏自动出现在 `dist/ports/` 和 gamelist 中。

## 当前游戏

| 游戏 | 源码目录 | 状态 |
|:---|:---|:---|
| 3D桌球 | `src/billiards3d` | 已发布 |
| 五子棋 | `src/gomoku` | 已发布 |
| 扑克牌桌 | `src/poker` | 已发布 |
| 背单词 | `src/wordpet` | 已发布 |
| 俄罗斯方块 | `src/tetris` | WIP（缺二进制与元数据，不打包） |

## 其它

- `.gitattributes` 强制 `*.sh` 为 LF 行尾，避免 Windows 检出后 CRLF 导致 ArkOS 上无法启动。
- `dist/ports/`、`build*/`、`tmp/`、`*.aarch64` 均为可重建产物，不入库。
- GPK 解包工具的二进制不在仓库中，用 `tools/gpk-unpack/Dockerfile` 重建。
