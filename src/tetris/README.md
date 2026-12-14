# 俄罗斯方块 (tetris)

R36S / ArkOS 原生 Tetris（aarch64 + SDL2）：7-bag 随机器、SRS 踢墙、幽灵块、Hold 与 5 个预览；计分支持消行、连击、T-Spin、B2B、全消，等级递进速度；包含经典 / Zen / 竞速三种模式。

![俄罗斯方块界面](assets/cover.png)

## 运行 / Install

PortMaster 包：根目录启动器 `俄罗斯方块.sh` + 数据目录 `tetris/`。默认开启 2 倍超采样抗锯齿；若掌机性能不足，可在启动器环境中设置 `R36S_NO_AA=1` 关闭。

## 操作 / Controls

| 动作 | 按键 |
|:---|:---|
| 左右移动 | 方向键 `←` `→` / `A` `D`（长按 DAS 150ms、ARR 40ms） |
| 软降 | `↓` / `S` |
| 硬降 | `空格` |
| 逆时针旋转 | `Z` / `Q` |
| 顺时针旋转 | `X` / `↑` / `W` |
| 暂存（Hold） | `C` / `左 Shift` |
| 暂停 | `ESC` / `P` |
| 确认 / 返回菜单 | `回车` |

## 抗锯齿 / Anti-aliasing

渲染时先绘制到 2 倍分辨率（1280×960）的离屏 TARGET 纹理，再通过线性过滤降采样到 640×480 窗口；同时对方块边缘做 alpha 柔化。抗锯齿开关：

```sh
export R36S_NO_AA=1   # 关闭抗锯齿（更快）
```

实现位于 `src/main.c` 的 `aaWanted` / `createAaTarget` / `frameBegin` / `frameEnd`，`src/render.c` 统一由 `frameEnd` 提交画面。

## 构建 / Build

```sh
# 交叉编译（Docker + aarch64 工具链）
./build-cross.sh
# Windows 本机（仓库根目录，Visual Studio + vcpkg）
..\..\scripts\build-windows.cmd tetris
```

产物：`tetris.aarch64`。源码含自检与截图模式：

```sh
tetris --self-test                                  # 24/24 PASS
tetris --snapshot out.bmp --seed 4242 --mode 0      # 生成界面截图
```

`assets/cover.png` 即由 `--snapshot` 生成的真实游戏界面（BMP 转 PNG）。构建产物不入库，由仓库根目录的 `scripts/package.sh` 组装到 `dist/ports/`。
