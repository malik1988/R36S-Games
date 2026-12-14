#include "renderer.h"

#include "game.h"
#include "text.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

const int CELL = 27;
const int PAD = 15;
const int BOARD_LEFT = 16;
const int BOARD_TOP = 42;
const int BOARD_W = CELL * (BOARD_N - 1) + PAD * 2;
const int BOARD_H = BOARD_W;
const int GRID_X = BOARD_LEFT + PAD;
const int GRID_Y = BOARD_TOP + PAD;
const int PANEL_X = 432;
const int PANEL_W = 196;
const int PANEL_H = BOARD_H;
const int TOP_BAR_H = 38;

const TextColor COLOR_TEXT = {232, 238, 246};
const TextColor COLOR_DIM = {148, 162, 180};
const TextColor COLOR_FAINT = {104, 118, 138};
const TextColor COLOR_ACCENT = {92, 200, 170};
const TextColor COLOR_GOLD = {240, 198, 96};
const TextColor COLOR_WARN = {236, 116, 96};

SDL_Color rgba(unsigned char r, unsigned char g, unsigned char b, unsigned char a)
{
    SDL_Color c;
    c.r = r;
    c.g = g;
    c.b = b;
    c.a = a;
    return c;
}

SDL_Color mixColor(SDL_Color a, SDL_Color b, int num, int den)
{
    if (den <= 0) return a;
    SDL_Color c;
    c.r = (unsigned char)(a.r + (b.r - a.r) * num / den);
    c.g = (unsigned char)(a.g + (b.g - a.g) * num / den);
    c.b = (unsigned char)(a.b + (b.b - a.b) * num / den);
    c.a = (unsigned char)(a.a + (b.a - a.a) * num / den);
    return c;
}

void fillRectColor(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c)
{
    if (w <= 0 || h <= 0 || c.a == 0) return;
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    SDL_RenderFillRect(r, &rect);
}

void fillCircleSolid(SDL_Renderer *r, int cx, int cy, int radius, SDL_Color c)
{
    for (int dy = -radius; dy <= radius; ++dy) {
        int half = (int)std::sqrt((double)radius * radius - (double)dy * dy);
        fillRectColor(r, cx - half, cy + dy, half * 2 + 1, 1, c);
    }
}

void fillCircleGradient(SDL_Renderer *r, int cx, int cy, int radius,
                        SDL_Color top, SDL_Color bottom)
{
    if (radius <= 0) return;
    for (int dy = -radius; dy <= radius; ++dy) {
        int half = (int)std::sqrt((double)radius * radius - (double)dy * dy);
        int num = (dy + radius) * 1000;
        fillRectColor(r, cx - half, cy + dy, half * 2 + 1, 1,
                      mixColor(top, bottom, num, radius * 2000));
    }
}

void circleOutline(SDL_Renderer *r, int cx, int cy, int radius, SDL_Color c,
                   int thickness)
{
    if (radius <= 0) return;
    for (int dy = -radius; dy <= radius; ++dy) {
        int half = (int)std::sqrt((double)radius * radius - (double)dy * dy);
        fillRectColor(r, cx - half, cy + dy, thickness, 1, c);
        fillRectColor(r, cx + half - thickness + 1, cy + dy, thickness, 1, c);
    }
}

void fillRoundRect(SDL_Renderer *r, int x, int y, int w, int h, int radius,
                   SDL_Color c)
{
    if (radius < 2) radius = 2;
    fillRectColor(r, x + radius, y, w - radius * 2, h, c);
    fillRectColor(r, x, y + radius, w, h - radius * 2, c);
    fillCircleSolid(r, x + radius, y + radius, radius, c);
    fillCircleSolid(r, x + w - radius - 1, y + radius, radius, c);
    fillCircleSolid(r, x + radius, y + h - radius - 1, radius, c);
    fillCircleSolid(r, x + w - radius - 1, y + h - radius - 1, radius, c);
}

void thickLine(SDL_Renderer *r, int x1, int y1, int x2, int y2, int thickness,
               SDL_Color c)
{
    int steps = std::max(std::abs(x2 - x1), std::abs(y2 - y1));
    if (steps <= 0) return;
    for (int i = 0; i <= steps; ++i) {
        int x = x1 + (x2 - x1) * i / steps;
        int y = y1 + (y2 - y1) * i / steps;
        fillRectColor(r, x - thickness / 2, y - thickness / 2, thickness,
                      thickness, c);
    }
}

int cellX(int x) { return GRID_X + x * CELL; }
int cellY(int y) { return GRID_Y + y * CELL; }

void drawStone(SDL_Renderer *r, int cx, int cy, int radius, int color,
               int alpha)
{
    if (radius <= 0) return;
    if (alpha < 0) alpha = 0;
    if (alpha > 255) alpha = 255;

    SDL_Color shadow = rgba(4, 6, 10, (unsigned char)(alpha * 70 / 255));
    fillCircleSolid(r, cx + 2, cy + 3, radius + 1, shadow);

    SDL_Color top, bottom;
    if (color == CELL_BLACK) {
        top = rgba(80, 85, 96, (unsigned char)alpha);
        bottom = rgba(20, 22, 28, (unsigned char)alpha);
    } else {
        top = rgba(252, 253, 255, (unsigned char)alpha);
        bottom = rgba(192, 198, 210, (unsigned char)alpha);
    }
    fillCircleGradient(r, cx, cy, radius, top, bottom);

    SDL_Color rim = color == CELL_BLACK
                        ? rgba(120, 126, 140, (unsigned char)(alpha * 120 / 255))
                        : rgba(150, 156, 170, (unsigned char)(alpha * 130 / 255));
    circleOutline(r, cx, cy, radius, rim, 1);

    int glossR = radius * 2 / 5;
    SDL_Color gloss =
        color == CELL_BLACK
            ? rgba(220, 228, 240, (unsigned char)(alpha * 60 / 255))
            : rgba(255, 255, 255, (unsigned char)(alpha * 130 / 255));
    fillCircleSolid(r, cx - radius / 3, cy - radius / 3 - 1, glossR, gloss);
}

void drawCornerBrackets(SDL_Renderer *r, int cx, int cy, int half, int len,
                        int thickness, SDL_Color c)
{
    int left = cx - half;
    int right = cx + half;
    int top = cy - half;
    int bottom = cy + half;
    fillRectColor(r, left, top, len, thickness, c);
    fillRectColor(r, left, top, thickness, len, c);
    fillRectColor(r, right - len + 1, top, len, thickness, c);
    fillRectColor(r, right - thickness + 1, top, thickness, len, c);
    fillRectColor(r, left, bottom - thickness + 1, len, thickness, c);
    fillRectColor(r, left, bottom - len + 1, thickness, len, c);
    fillRectColor(r, right - len + 1, bottom - thickness + 1, len, thickness, c);
    fillRectColor(r, right - thickness + 1, bottom - len + 1, thickness, len, c);
}

void drawBackdrop(SDL_Renderer *r)
{
    SDL_Color top = rgba(13, 17, 25, 255);
    SDL_Color bottom = rgba(33, 41, 56, 255);
    for (int y = 0; y < VIEW_H; y += 4) {
        int h = (y + 4 <= VIEW_H) ? 4 : VIEW_H - y;
        fillRectColor(r, 0, y, VIEW_W, h, mixColor(top, bottom, y, VIEW_H));
    }
}

void drawMenuBackdrop(SDL_Renderer *r)
{
    SDL_Color line = rgba(120, 190, 172, 14);
    for (int i = 0; i < BOARD_N; ++i) {
        fillRectColor(r, 0, GRID_Y + i * CELL, VIEW_W, 1, line);
        fillRectColor(r, GRID_X + i * CELL, 0, 1, VIEW_H, line);
    }
    drawStone(r, 86, 168, 34, CELL_BLACK, 40);
    drawStone(r, 554, 168, 34, CELL_WHITE, 46);
}

void drawTopBar(SDL_Renderer *r, const Game *g)
{
    fillRectColor(r, 0, 0, VIEW_W, TOP_BAR_H, rgba(10, 13, 20, 255));
    fillRectColor(r, 0, TOP_BAR_H - 1, VIEW_W, 1, rgba(72, 86, 104, 180));

    textDraw(r, 16, 11, "五子棋", 16, COLOR_TEXT);

    char info[64];
    if (g->phase == PHASE_MENU) {
        std::snprintf(info, sizeof(info), "GOMOKU");
    } else if (g->mode == MODE_SINGLE) {
        std::snprintf(info, sizeof(info), "单人 / %s",
                      gameDifficultyName(g->difficulty));
    } else {
        std::snprintf(info, sizeof(info), "双人 / 同机对战");
    }
    textDrawRight(r, VIEW_W - 16, 11, info, 16, COLOR_DIM);
}

void drawBoardBody(SDL_Renderer *r)
{
    fillRectColor(r, BOARD_LEFT + 3, BOARD_TOP + 4, BOARD_W, BOARD_H,
                  rgba(0, 0, 0, 90));
    fillRectColor(r, BOARD_LEFT - 2, BOARD_TOP - 2, BOARD_W + 4, BOARD_H + 4,
                  rgba(78, 54, 28, 255));

    SDL_Color woodTop = rgba(222, 179, 112, 255);
    SDL_Color woodBottom = rgba(190, 145, 84, 255);
    for (int y = BOARD_TOP; y < BOARD_TOP + BOARD_H; ++y) {
        fillRectColor(r, BOARD_LEFT, y, BOARD_W, 1,
                      mixColor(woodTop, woodBottom,
                               (y - BOARD_TOP) * 1000, BOARD_H * 1000));
    }

    /* Grain streaks keep the wood from looking like a flat gradient. */
    for (int y = BOARD_TOP + 3; y < BOARD_TOP + BOARD_H - 2; y += 9) {
        int wobble = (y * 37) % 11;
        fillRectColor(r, BOARD_LEFT + 3, y + wobble / 4, BOARD_W - 6, 1,
                      rgba(150, 108, 58, 34));
    }
    for (int y = BOARD_TOP + 6; y < BOARD_TOP + BOARD_H - 2; y += 23) {
        fillRectColor(r, BOARD_LEFT + 8, y, BOARD_W - 16, 1,
                      rgba(236, 205, 152, 26));
    }

    fillRectColor(r, BOARD_LEFT, BOARD_TOP, BOARD_W, 1, rgba(96, 66, 34, 255));
    fillRectColor(r, BOARD_LEFT, BOARD_TOP + BOARD_H - 1, BOARD_W, 1,
                  rgba(96, 66, 34, 255));
    fillRectColor(r, BOARD_LEFT, BOARD_TOP, 1, BOARD_H, rgba(96, 66, 34, 255));
    fillRectColor(r, BOARD_LEFT + BOARD_W - 1, BOARD_TOP, 1, BOARD_H,
                  rgba(96, 66, 34, 255));

    SDL_Color grid = rgba(84, 58, 28, 190);
    for (int i = 0; i < BOARD_N; ++i) {
        fillRectColor(r, cellX(i), GRID_Y, 1, (BOARD_N - 1) * CELL + 1, grid);
        fillRectColor(r, GRID_X, cellY(i), (BOARD_N - 1) * CELL + 1, 1, grid);
    }

    static const int stars[5][2] = {{3, 3}, {11, 3}, {3, 11}, {11, 11}, {7, 7}};
    for (int i = 0; i < 5; ++i) {
        int radius = (stars[i][0] == 7) ? 4 : 3;
        fillCircleSolid(r, cellX(stars[i][0]), cellY(stars[i][1]), radius,
                        rgba(74, 50, 24, 255));
    }
}

void drawStones(SDL_Renderer *r, const Game *g)
{
    for (int y = 0; y < BOARD_N; ++y) {
        for (int x = 0; x < BOARD_N; ++x) {
            int value = g->board[y][x];
            if (value == CELL_EMPTY) continue;
            int radius = CELL * 43 / 100;
            if (g->placeAnim > 0 && g->placeX == x && g->placeY == y) {
                /* Stones grow into place over ~240ms. */
                int t = 240 - g->placeAnim;
                if (t < 40) radius = radius * 55 / 100;
                else if (t < 90) radius = radius * 78 / 100;
                else if (t < 140) radius = radius * 94 / 100;
            }
            drawStone(r, cellX(x), cellY(y), radius, value, 255);
        }
    }
}

void drawWinHighlight(SDL_Renderer *r, const Game *g)
{
    if (g->winner != CELL_BLACK && g->winner != CELL_WHITE) return;
    int pulse = (g->pulseMs / 90) % 2;
    SDL_Color line = rgba(248, 214, 118, pulse ? 170 : 110);
    thickLine(r, cellX(g->winX1), cellY(g->winY1), cellX(g->winX2),
              cellY(g->winY2), 9, line);
}

void drawLastMarker(SDL_Renderer *r, const Game *g)
{
    if (g->lastX < 0 || g->lastY < 0) return;
    int cx = cellX(g->lastX);
    int cy = cellY(g->lastY);
    int radius = CELL * 43 / 100;
    int pulse = (g->pulseMs / 260) % 10;
    SDL_Color ring = rgba(92, 200, 170, (unsigned char)(110 + pulse * 9));
    circleOutline(r, cx, cy, radius + 3, ring, 2);

    int value = g->board[g->lastY][g->lastX];
    SDL_Color dot = value == CELL_BLACK ? rgba(236, 242, 250, 200)
                                       : rgba(34, 38, 46, 200);
    fillCircleSolid(r, cx, cy, 2, dot);
}

void drawHintMarker(SDL_Renderer *r, const Game *g)
{
    if (g->hintTimer <= 0 || g->hintX < 0) return;
    int cx = cellX(g->hintX);
    int cy = cellY(g->hintY);
    int radius = CELL * 43 / 100;
    int pulse = (g->pulseMs / 120) % 8;

    /* A translucent stone plus a double gold ring: readable even when the
       suggested point sits inside a dense cluster. */
    drawStone(r, cx, cy, radius, g->turn, 120);
    circleOutline(r, cx, cy, radius + 5 + pulse / 2,
                  rgba(240, 198, 96, (unsigned char)(60 + pulse * 10)), 2);
    circleOutline(r, cx, cy, radius + 2,
                  rgba(250, 212, 110, (unsigned char)(190 + pulse * 6)), 2);
    fillCircleSolid(r, cx, cy, 3, rgba(250, 212, 110, 230));
}

void drawCursor(SDL_Renderer *r, const Game *g)
{
    if (g->phase != PHASE_PLAY) return;
    int cx = cellX(g->cursorX);
    int cy = cellY(g->cursorY);
    int radius = CELL * 43 / 100;
    int value = g->board[g->cursorY][g->cursorX];

    if (value == CELL_EMPTY && gameHumanTurn(g)) {
        drawStone(r, cx, cy, radius, g->turn, 96);
    }

    int pulse = (g->pulseMs / 140) % 6;
    SDL_Color color = value == CELL_EMPTY
                          ? rgba(92, 200, 170, (unsigned char)(190 + pulse * 10))
                          : rgba(240, 198, 96, 220);
    drawCornerBrackets(r, cx, cy, radius + 6, 8, 2, color);
}

void drawSidePanel(SDL_Renderer *r, const Game *g)
{
    fillRectColor(r, PANEL_X, BOARD_TOP, PANEL_W, PANEL_H, rgba(20, 25, 34, 245));
    fillRectColor(r, PANEL_X, BOARD_TOP, 1, PANEL_H, rgba(64, 78, 96, 200));
    fillRectColor(r, PANEL_X + PANEL_W - 1, BOARD_TOP, 1, PANEL_H,
                  rgba(64, 78, 96, 200));
    fillRectColor(r, PANEL_X, BOARD_TOP, PANEL_W, 1, rgba(64, 78, 96, 200));
    fillRectColor(r, PANEL_X, BOARD_TOP + PANEL_H - 1, PANEL_W, 1,
                  rgba(64, 78, 96, 200));

    const int left = PANEL_X + 14;
    int turn = g->turn;
    if (g->winner == CELL_BLACK || g->winner == CELL_WHITE) turn = g->winner;

    textDraw(r, left, BOARD_TOP + 12, "当前回合", 16, COLOR_DIM);

    drawStone(r, left + 12, BOARD_TOP + 52, 12, turn, 255);
    const char *turnName = turn == CELL_BLACK ? "黑棋" : "白棋";
    textDraw(r, left + 32, BOARD_TOP + 38, turnName, 24, COLOR_TEXT);

    char status[64];
    if (g->winner == CELL_DRAW) {
        std::snprintf(status, sizeof(status), "平局");
    } else if (g->winner != 0) {
        std::snprintf(status, sizeof(status), "%s获胜",
                      g->winner == CELL_BLACK ? "黑棋" : "白棋");
    } else if (g->mode == MODE_SINGLE && g->turn == CELL_WHITE) {
        int dots = (g->thinkMs / 320) % 4;
        std::snprintf(status, sizeof(status), "电脑思考%s",
                      dots == 0 ? "" : (dots == 1 ? "." : (dots == 2 ? ".." : "...")));
    } else if (g->mode == MODE_SINGLE) {
        std::snprintf(status, sizeof(status), "轮到你落子");
    } else {
        std::snprintf(status, sizeof(status), "%s方落子",
                      g->turn == CELL_BLACK ? "黑" : "白");
    }
    textDraw(r, left, BOARD_TOP + 72, status, 16, COLOR_ACCENT);

    char line[64];
    std::snprintf(line, sizeof(line), "第 %d 手", g->moveCount);
    textDraw(r, left, BOARD_TOP + 100, line, 16, COLOR_DIM);

    if (g->lastX >= 0) {
        std::snprintf(line, sizeof(line), "上一手 %c%d", 'A' + g->lastX,
                      g->lastY + 1);
    } else {
        std::snprintf(line, sizeof(line), "上一手 -");
    }
    textDraw(r, left, BOARD_TOP + 122, line, 16, COLOR_DIM);

    if (g->mode == MODE_SINGLE) {
        std::snprintf(line, sizeof(line), "难度 %s",
                      gameDifficultyName(g->difficulty));
    } else {
        std::snprintf(line, sizeof(line), "同机对战");
    }
    textDraw(r, left, BOARD_TOP + 144, line, 16, COLOR_DIM);

    fillRectColor(r, left, BOARD_TOP + 170, PANEL_W - 28, 1,
                  rgba(64, 78, 96, 160));
    textDraw(r, left, BOARD_TOP + 180, "操作", 16, COLOR_FAINT);

    static const char *const controls[6] = {
        "A 落子", "B 悔棋", "X 提示", "Y 重开", "方向键 移动", "START 暂停"};
    for (int i = 0; i < 6; ++i) {
        textDraw(r, left, BOARD_TOP + 202 + i * 21, controls[i], 16, COLOR_DIM);
    }

    int blackCount = 0;
    int whiteCount = 0;
    for (int y = 0; y < BOARD_N; ++y) {
        for (int x = 0; x < BOARD_N; ++x) {
            if (g->board[y][x] == CELL_BLACK) ++blackCount;
            else if (g->board[y][x] == CELL_WHITE) ++whiteCount;
        }
    }
    std::snprintf(line, sizeof(line), "黑 %d   白 %d", blackCount, whiteCount);
    textDraw(r, left, BOARD_TOP + PANEL_H - 30, line, 16, COLOR_DIM);
}

void drawMenu(SDL_Renderer *r, const Game *g)
{
    drawMenuBackdrop(r);

    textDrawCenter(r, VIEW_W / 2, 46, "五子棋", 48, COLOR_TEXT);
    textDrawCenter(r, VIEW_W / 2, 104, "GOMOKU - FIVE IN A ROW", 16, COLOR_DIM);

    static const char *const items[2] = {"单人模式", "双人模式"};
    for (int i = 0; i < 2; ++i) {
        int x = 186;
        int y = 176 + i * 56;
        int w = 268;
        int h = 48;
        bool selected = g->menuIndex == i;
        if (selected) {
            fillRoundRect(r, x, y, w, h, 8, rgba(36, 62, 68, 255));
            fillRectColor(r, x, y + 6, 4, h - 12, rgba(240, 198, 96, 255));
            fillRectColor(r, x + 2, y, w - 4, 1, rgba(92, 200, 170, 190));
            fillRectColor(r, x + 2, y + h - 1, w - 4, 1, rgba(92, 200, 170, 190));
        } else {
            fillRoundRect(r, x, y, w, h, 8, rgba(24, 30, 40, 255));
        }
        textDrawCenter(r, VIEW_W / 2, y + 10, items[i], 28,
                       selected ? COLOR_TEXT : COLOR_DIM);
    }

    textDrawCenter(r, VIEW_W / 2, 296, "难度", 16, COLOR_FAINT);
    if (g->menuIndex == 0) {
        static const char *const levels[3] = {"简单", "普通", "困难"};
        int segmentW = 96;
        int gap = 6;
        int startX = (VIEW_W - (segmentW * 3 + gap * 2)) / 2;
        for (int i = 0; i < 3; ++i) {
            int x = startX + i * (segmentW + gap);
            int y = 322;
            bool selected = g->menuDifficulty == i;
            if (selected) {
                fillRoundRect(r, x, y, segmentW, 38, 8, rgba(44, 78, 72, 255));
                fillRectColor(r, x + 1, y, segmentW - 2, 1,
                              rgba(92, 200, 170, 200));
                fillRectColor(r, x + 1, y + 37, segmentW - 2, 1,
                              rgba(92, 200, 170, 200));
            } else {
                fillRoundRect(r, x, y, segmentW, 38, 8, rgba(24, 30, 40, 255));
            }
            textDrawCenter(r, x + segmentW / 2, y + 8, levels[i], 20,
                           selected ? COLOR_GOLD : COLOR_DIM);
        }
    } else {
        textDrawCenter(r, VIEW_W / 2, 332, "同机对战 轮流落子", 20, COLOR_DIM);
    }

    textDrawCenter(r, VIEW_W / 2, 392,
                   "方向键 选择   A 开始   START 退出", 16, COLOR_DIM);
    textDrawCenter(r, VIEW_W / 2, 420, "黑棋先行 任意方向五连即胜", 16,
                   COLOR_FAINT);
}

/* After the losing position is dimmed, the winning five are lifted back to the
   front so the result overlay never hides the finished line. */
void drawWinShowcase(SDL_Renderer *r, const Game *g)
{
    if (g->winner != CELL_BLACK && g->winner != CELL_WHITE) return;
    int dx = (g->winX2 > g->winX1) - (g->winX2 < g->winX1);
    int dy = (g->winY2 > g->winY1) - (g->winY2 < g->winY1);
    int steps = std::max(std::abs(g->winX2 - g->winX1),
                         std::abs(g->winY2 - g->winY1));
    int radius = CELL * 43 / 100;

    for (int i = 0; i <= steps; ++i) {
        fillCircleSolid(r, cellX(g->winX1 + dx * i), cellY(g->winY1 + dy * i),
                        radius + 6, rgba(248, 214, 118, 60));
    }
    thickLine(r, cellX(g->winX1), cellY(g->winY1), cellX(g->winX2),
              cellY(g->winY2), 7, rgba(238, 190, 78, 190));
    for (int i = 0; i <= steps; ++i) {
        drawStone(r, cellX(g->winX1 + dx * i), cellY(g->winY1 + dy * i),
                  radius, g->winner, 255);
    }
    for (int i = 0; i <= steps; ++i) {
        circleOutline(r, cellX(g->winX1 + dx * i), cellY(g->winY1 + dy * i),
                      radius + 4, rgba(248, 214, 118, 230), 2);
    }
}

void drawOverOverlay(SDL_Renderer *r, const Game *g)
{
    fillRectColor(r, 0, 0, VIEW_W, VIEW_H, rgba(6, 9, 14, 160));
    drawWinShowcase(r, g);

    int x = 120;
    int y = 290;
    int w = 400;
    int h = 150;
    fillRoundRect(r, x - 2, y - 2, w + 4, h + 4, 12, rgba(92, 200, 170, 120));
    fillRoundRect(r, x, y, w, h, 12, rgba(24, 29, 38, 255));

    const char *title;
    if (g->winner == CELL_DRAW) title = "平局";
    else if (g->winner == CELL_BLACK) title = "黑棋获胜";
    else title = "白棋获胜";

    if (g->winner == CELL_BLACK || g->winner == CELL_WHITE) {
        drawStone(r, x + 52, y + 36, 16, g->winner, 255);
    }
    textDrawCenter(r, x + w / 2, y + 16, title, 32, COLOR_GOLD);

    char info[64];
    if (g->winner == CELL_DRAW) {
        std::snprintf(info, sizeof(info), "棋盘已满，共 %d 手", g->moveCount);
    } else {
        std::snprintf(info, sizeof(info), "共 %d 手", g->moveCount);
    }
    textDrawCenter(r, x + w / 2, y + 54, info, 16, COLOR_DIM);

    fillRectColor(r, x + 30, y + 86, w - 60, 1, rgba(64, 78, 96, 180));
    textDrawCenter(r, x + w / 2, y + 102, "A 再战一局     B 返回菜单", 20,
                   COLOR_TEXT);
}

void drawPauseOverlay(SDL_Renderer *r, const Game *g)
{
    fillRectColor(r, 0, 0, VIEW_W, VIEW_H, rgba(6, 9, 14, 160));

    int x = 180;
    int y = 104;
    int w = 280;
    int h = 292;
    fillRoundRect(r, x - 2, y - 2, w + 4, h + 4, 12, rgba(92, 200, 170, 110));
    fillRoundRect(r, x, y, w, h, 12, rgba(24, 29, 38, 255));

    textDrawCenter(r, VIEW_W / 2, y + 22, "暂停", 32, COLOR_TEXT);

    static const char *const items[PAUSE_ITEM_COUNT] = {
        "继续游戏", "重新开始", "返回主菜单", "退出游戏"};
    for (int i = 0; i < PAUSE_ITEM_COUNT; ++i) {
        int itemY = y + 78 + i * 40;
        bool selected = g->pauseIndex == i;
        if (selected) {
            fillRectColor(r, x + 24, itemY - 2, w - 48, 30, rgba(44, 78, 72, 255));
            fillRectColor(r, x + 24, itemY - 2, 3, 30, rgba(240, 198, 96, 255));
        }
        textDrawCenter(r, VIEW_W / 2, itemY, items[i], 20,
                       selected ? COLOR_TEXT : COLOR_DIM);
    }

    textDrawCenter(r, VIEW_W / 2, y + h - 30, "A 确认   START 继续", 16,
                   COLOR_FAINT);
}

} // namespace

void renderFrame(SDL_Renderer *renderer, const Game *game)
{
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 10, 13, 20, 255);
    SDL_RenderClear(renderer);

    drawBackdrop(renderer);
    drawTopBar(renderer, game);

    if (game->phase == PHASE_MENU) {
        drawMenu(renderer, game);
        return;
    }

    drawBoardBody(renderer);
    drawWinHighlight(renderer, game);
    drawStones(renderer, game);
    drawLastMarker(renderer, game);
    drawHintMarker(renderer, game);
    drawCursor(renderer, game);
    drawSidePanel(renderer, game);

    if (game->phase == PHASE_OVER) drawOverOverlay(renderer, game);
    else if (game->phase == PHASE_PAUSE) drawPauseOverlay(renderer, game);
}

static void put32(unsigned char *p, unsigned int v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

bool renderSaveBmp(SDL_Renderer *renderer, const char *path)
{
    if (!renderer || !path) return false;
    int w = 0, h = 0;
    if (SDL_GetRendererOutputSize(renderer, &w, &h) < 0 || w <= 0 || h <= 0) return false;
    const int pitch = w * 4;
    unsigned char *pixels = (unsigned char *)std::malloc((size_t)w * h * 4);
    const int rowSize = (w * 3 + 3) & ~3;
    unsigned char *row = (unsigned char *)std::malloc((size_t)rowSize);
    if (!pixels || !row) {
        std::free(pixels);
        std::free(row);
        return false;
    }
    if (SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ABGR8888,
                             pixels, pitch) < 0) {
        std::free(pixels);
        std::free(row);
        return false;
    }

    unsigned char header[54];
    std::memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    put32(header + 2, 54u + (unsigned int)rowSize * (unsigned int)h);
    put32(header + 10, 54u);
    put32(header + 14, 40u);
    put32(header + 18, (unsigned int)w);
    put32(header + 22, (unsigned int)h);
    header[26] = 1;
    header[28] = 24;
    put32(header + 34, (unsigned int)rowSize * (unsigned int)h);

    FILE *f = std::fopen(path, "wb");
    if (!f) {
        std::free(pixels);
        std::free(row);
        return false;
    }
    std::fwrite(header, 1, sizeof(header), f);
    for (int y = h - 1; y >= 0; --y) {
        unsigned char *src = pixels + (size_t)y * pitch;
        /* Readback is ABGR8888: little-endian bytes are R,G,B,A while a 24-bit
           BMP row stores B,G,R. */
        for (int x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        std::fwrite(row, 1, (size_t)rowSize, f);
    }
    std::fclose(f);
    std::free(pixels);
    std::free(row);
    return true;
}
