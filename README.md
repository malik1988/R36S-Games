# R36S 本地 Ports 项目

为 R36S / ArkOS 掌机自研 PortMaster 游戏的项目仓库。采用**源码与制品分离**的结构：源码在 `src/`，最终可部署制品由脚本生成到 `dist/ports/`。

## 目录结构

```
ports/                  仓库根
├── src/<game>/         游戏源码（自包含：CMakeLists/src/Dockerfile.cross/build-cross.sh）
│   ├── meta/           启动器 .sh + gameinfo.xml + port.json（制品元数据源）
│   └── assets/         封面 cover.png / 界面截图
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

## 当前游戏

| 游戏 | 源码目录 | 状态 |
|:---|:---|:---|
| 3D桌球 | `src/billiards3d` | 已发布 |
| 五子棋 | `src/gomoku` | 已发布 |
| 扑克牌桌 | `src/poker` | 已发布 |
| 背单词 | `src/wordpet` | 已发布 |
| 俄罗斯方块 | `src/tetris` | 已发布 |

## 子项目介绍

### 3D桌球（billiards3d）

带透视球台、瞄准辅助线与真实球碰撞的迷你 3D 台球游戏，支持电脑对战或双人同机，另有 8 球 / 9 球 / 斯诺克三种规则与逐步教学模式。开箱即玩，仅依赖系统 SDL2。

| 动作 | 按键 |
|:---|:---|
| 瞄准 / 击球点 | 右摇杆；方向键微调 |
| 力度 | `L1/L2` 减小、`R1/R2` 增大（键盘 `Q`/`E`） |
| 击球 / 确认 | `A` |
| 瞄准辅助线 | `B` |
| 球号视图 / 3D-2D 切换 | `X` / `Y` |
| 暂停 | `START` |

![3D桌球界面](src/billiards3d/assets/cover.png)

### 五子棋（gomoku）

15×15 棋盘，单人挑战三档难度的电脑或双人同机对战；黑棋先行，横、竖、斜任意方向五连即胜。字形与音效均由程序生成，无外部资源依赖。

| 动作 | 按键 |
|:---|:---|
| 移动光标 / 菜单 | 十字键或左摇杆 |
| 落子 / 确认 | `A` |
| 悔棋 / 返回 | `B` |
| 提示 | `X`（困难难度搜索推荐落点） |
| 重新开始 | `Y` |
| 暂停菜单 | `START` |
| 单人难度切换 | 主菜单 `←` `→` |

![五子棋界面](src/gomoku/assets/cover.png)

### 扑克牌桌（poker）

一款掌上牌桌，内含**斗地主**（三人叫分抢地主、炸弹春天翻倍）与**升级/80 分**（四人两队、两副牌、亮主扣底、打级过 A）两种玩法。牌面、中文点阵与音效全部程序绘制，无需图片资源。

| 动作 | 按键 |
|:---|:---|
| 菜单 / 选牌 | 十字键或左摇杆 |
| 选牌 / 出牌 / 确认 | `A` |
| 出牌 / 扣底确认 | `Y` |
| 提示 | `X` |
| 取消 / 不要 | `B` |
| 查看规则 | `SELECT`（`←` `→` 翻页） |
| 暂停 | `START` |

![扑克牌桌界面](src/poker/assets/cover.png)

### 背单词（wordpet）

「单词小宠」：支持把 CSV 词库预编译为内嵌中文点阵与发音音频的 `.wbp` 插件。先选游戏模式（经典 / 连击 / 限时 / 养成 / 听音 / 找单词），再选词库；找单词模式在 8×8 字母格中用方向键移动光标，`A` 选起点与终点划出隐藏单词，`B` 取消。

![背单词界面](src/wordpet/assets/cover.png)

### 俄罗斯方块（tetris）

完整 Tetris 玩法：7-bag 随机器、SRS 踢墙、幽灵块、Hold、5 个预览，计分支持消行 / 连击 / T-Spin / B2B / 全消，等级递进速度，含经典 / Zen / 竞速三种模式。

**抗锯齿**：默认以 2 倍分辨率离屏渲染再用线性过滤降采样（`R36S_NO_AA=1` 可关闭以换取性能）。

| 动作 | 按键 |
|:---|:---|
| 左右移动 | 方向键 `←` `→` / `A` `D` |
| 旋转 | `Z`（逆时针）/ `X`、`↑`（顺时针） |
| 软降 / 硬降 | `↓` / `空格` |
| 暂存（Hold） | `C` / `左 Shift` |
| 暂停 / 确认 | `ESC` / `回车` |

![俄罗斯方块界面](src/tetris/assets/cover.png)

### GPK 解包工具（tools/gpk-unpack）

用于解包 / 校验 GPK 格式游戏包的命令行工具，以 Dockerfile 方式提供（`Dockerfile`、`entrypoint.sh`）；编译出的 `gpk-unpack` / `gpk-verify` 二进制不入库，避免把平台相关产物带进仓库。

## 新增游戏

1. 在 `src/` 下新建 `<game>/`，放入 `CMakeLists.txt`、`src/`、`Dockerfile.cross`、`build-cross.sh`、`toolchain-aarch64.cmake`、`vcpkg.json`。
2. 建 `meta/`：放入启动器 `.sh`（`GAMEDIR` 使用 `$(dirname BASH_SOURCE)/<game>` 兜底）、`gameinfo.xml`（含 `<path>./<启动器名>.sh</path>` 等条目）、`port.json`。
3. 建 `assets/`：放入 `cover.png`。
4. 跑 `build-all.sh && package.sh && verify.sh`，新游戏自动出现在 `dist/ports/` 和 gamelist 中。

## 其它

- `.gitattributes` 强制 `*.sh` 为 LF 行尾，避免 Windows 检出后 CRLF 导致掌机无法启动。
- `dist/ports/`、`build*/`、`tmp/`、`*.aarch64` 均为可重建产物，不入库。
- 构建与截图细节见 [docs/BUILD.md](docs/BUILD.md)。
