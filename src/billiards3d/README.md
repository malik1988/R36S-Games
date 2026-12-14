# 3D桌球 (billiards3d)

一款为 R36S / ArkOS 原生编译的迷你 3D 台球游戏（aarch64 + SDL2）：透视球台、瞄准辅助线、真实球碰球与库边反弹，可与电脑对战或双人同机对战。出杆、进袋、库边碰撞与胜负都有程序内置合成音效，不需要音频文件。

内置三种球桌场景（美式台 / 小台 / 斯诺克比例台），台面尺寸、袋口大小、配色与球组会随场景变化；另有逐步教学模式，系统自动示范击球。

![3D桌球界面](assets/cover.png)

## 运行 / Install

PortMaster 包：根目录启动器 `3D桌球.sh` + 数据目录 `billiards3d/`，开箱即玩，唯一运行时依赖是系统自带的 SDL2。

## 操作 / Controls

| 动作 | 按键 |
|:---|:---|
| 瞄准方向 | 右摇杆左右（粗调）；方向键 `←`/`→` 微调 |
| 击球点微调 | 聚焦模式下右摇杆移动击球点；母球上青色圆环+十字显示球面，黄点显示击球点 |
| 力度 | `L1/L2` 减小、`R1/R2` 增大（键盘 `Q`/`E`） |
| 击球 / 确认 | `A`（或 `Space`/`Enter`） |
| 击球后快进滚动 | 按住 `A` |
| 瞄准辅助线开关 | `B` |
| 球号视图 | `X`（隐藏球体颜色，只显示球号；母球为 `C`） |
| 球桌 / 玩法 | 主菜单 `TABLE` 行，方向键切换 8-BALL / 9-BALL / SNOOKER |
| 教学模式 | 主菜单选 `TUTORIAL`，`A` 下一步、`B` 退出、`START` 暂停 |
| 3D / 2D 视角切换 | `Y` 或 `SELECT`（键盘 `V`） |
| 聚焦模式 | `R3` 切换，击球后自动退出（键盘 `F`） |
| 暂停 / 退出 | `START` 打开菜单（键盘 `Esc`/`P`） |

## 构建 / Build

```sh
# 交叉编译（Docker + aarch64 工具链）
./build-cross.sh
# Windows 本机（仓库根目录，Visual Studio + vcpkg）
..\..\scripts\build-windows.cmd billiards3d
```

产物：`billiards3d.aarch64`（ELF aarch64，动态链接 libSDL2-2.0.so.0）。构建产物不入库，由仓库根目录的 `scripts/package.sh` 组装到 `dist/ports/`。
