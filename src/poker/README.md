# 扑克牌桌 (Poker Table)

一款为 R36S / ArkOS 原生编译的掌上牌桌（aarch64 + SDL2），内含两种经典玩法：

- **斗地主**：三人叫分抢地主，地主拿 3 张底牌；完整牌型（单张、对子、三带一/二、顺子、连对、飞机带单/对、四带二、炸弹、王炸），炸弹与春天自动翻倍，积分累计。
- **升级（80 分）**：四人两队、两副牌，亮主定将、庄家拿底扣 8 张、必须跟花色、5/10/K 计分，守方 80 分上台、按分升级、先过 A 者赢。

全部牌面、中文点阵与音效由程序生成，无需任何图片或音频资源。音效由 `tools/gen_sfx.py` 离线合成为内嵌 PCM（出牌、发牌、炸弹、胜负、坐庄号角等 9 种）。画面经 2x 超采样抗锯齿（设置 `R36S_NO_AA=1` 可关闭）。

A native poker-table collection for the R36S: Dou Dizhu (Fight the Landlord) and Sheng Ji (Level/80-points tractor), fully self-contained art, CJK bitmap font and synthesized sounds.

![扑克牌桌界面](assets/cover.png)

## 运行 / Install

PortMaster 包：解压后得到根目录启动器 `扑克牌桌.sh` 和游戏目录 `poker/`，开箱即玩，只需系统自带的 SDL2。

Runs out of the box; the only runtime dependency is the system SDL2.

## 操作 / Controls

| 动作 | 按键 |
|:---|:---|
| 菜单 / 选牌 | 十字键或左摇杆（键盘方向键 / WASD） |
| 确认 / 选牌 / 出牌 | `A`（键盘 `Enter` / `Space`） |
| 出牌 / 扣底确认 | `Y`（键盘 `C`） |
| 提示 | `X`（键盘 `X` / `H`） |
| 取消 / 清空 / 不要 | `B`（键盘 `Backspace`） |
| 暂停菜单 | `START`（键盘 `Esc` / `P`）：继续 / 重开 / 主菜单 / 退出 |
| 玩法说明 | `SELECT`（键盘 `Tab`），`←` `→` 翻页 |
| 快速选牌 | `L` / `R` 肩键跳 5 张（键盘 `Q` / `E`） |

### 斗地主

- 叫分 1/2/3 分，3 分立即坐庄；三家不叫自动重新发牌。
- `A` 选/取消牌，`Y` 出牌，`X` 提示，没选牌时按 `B` 为不要。
- 炸弹/王炸每个倍数 ×2，春天/反春天再 ×2；本局得分 = 底分 × 倍数 × 10。

### 升级

- 你与北家一队；从打 2 开始，级牌、大小王与亮主花色都是主牌。
- 轮到你亮主时选择主牌花色（需持有该花色级牌），无人亮主则无主。
- 庄家（第一局为你）拿 8 张底牌后扣 8 张；`A` 选牌、`Y` 扣底、`B` 清空。
- 出牌必须跟花色/主牌，不可跟的牌会自动变暗；`X` 提示会移到建议的牌。
- 守方满 80 分上台，0/40/120/160 分分别升 3/2/1 级；先过 A 的队伍获胜。
- 简化规则：不计算甩牌、反主与抠底，底牌分数不计入。

## 构建 / Build

```sh
# 交叉编译（Docker + aarch64 工具链）
./build-cross.sh

# 本地自检（规则、AI 对局与结算共 190 项断言）
build/Release/poker.exe --self-test

# 截图（--aa 开启抗锯齿；不加为逐字节确定性输出，用于设备比对）
build/Release/poker.exe --snapshot out.bmp --screen ddz_play --seed 20261213 --aa
```

`--screen` 可选：`menu` `menu2` `rules_ddz` `rules_sj` `ddz_bid` `ddz_play` `ddz_over` `pause` `sj_declare` `sj_bury` `sj_play` `sj_follow` `sj_over`。

## 目录结构

- `src/`：C++ 源码（牌逻辑、AI、渲染、中文点阵字体生成脚本在 `tools/`）。
- 修改了 UI 文案后运行 `py -3 tools/gen_cjk_font.py` 重新生成 `src/cjk_font.h`。
