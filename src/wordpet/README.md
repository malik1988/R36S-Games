# 背单词 / 单词小宠 (wordpet)

一款为 R36S / ArkOS 原生编译的中文单词学习游戏（aarch64 + SDL2）。支持把 CSV 词库预编译为内嵌中文点阵与发音音频的 `.wbp` 词库插件——先选游戏模式、再选词库，无需额外资源文件即可离线使用。

![背单词界面](assets/cover.png)

## 玩法 / Modes

| 模式 | 说明 |
|:---|:---|
| 经典模式 | 答对一题加一分 |
| 连击模式 | 连击越高奖励越多 |
| 限时模式 | 答得越快奖励越高 |
| 养成模式 | 收集爱心一起进化 |
| 听音模式 | 听发音，选单词 |
| 找单词 | 在 8×8 字母格中找出隐藏单词 |

内置词库在 `banks/*.csv`（如 `builtin.csv`、`travel.csv`）；界面中文使用 `src/cjk_font.h` 中的点阵字形，发音由程序合成或来自预编译词库。

## 操作 / Controls

| 动作 | 按键 |
|:---|:---|
| 移动光标 / 选项 | 方向键 / 十字键 |
| 确认 / 选择答案 | `A`（键盘 `Enter`/`Space`） |
| 返回 / 取消 | `B` |
| 找单词：标记起点/终点 | `A`；`B` 取消 |
| 暂停菜单 | `START`（继续 / 重新开始 / 退出） |

## 构建 / Build

```sh
# 交叉编译（Docker + aarch64 工具链）
docker build -t r36s-wordpet-cross -f Dockerfile.cross .
# Windows 本机（仓库根目录，Visual Studio + vcpkg）
..\..\scripts\build-windows.cmd wordpet
```

产物：`wordpet.aarch64`。`third_party/minimp3` 用于 mp3 解码，`tools/mp3_to_wav.cpp` 等工具用于词库音频预处理。构建产物不入库，由仓库根目录的 `scripts/package.sh` 组装到 `dist/ports/`。
