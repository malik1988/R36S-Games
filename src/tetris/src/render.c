#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tetris.h"
#include "render.h"
#include "font.h"

#define BOARD_X 205
#define BOARD_Y 12
#define CELL 23
#define MINI_CELL 16

static const SDL_Color C_BG = {12, 16, 30, 255};
static const SDL_Color C_PANEL = {24, 32, 52, 255};
static const SDL_Color C_GRID = {42, 54, 82, 255};
static const SDL_Color C_TEXT = {210, 224, 245, 255};
static const SDL_Color C_DIM = {110, 130, 165, 255};
static const SDL_Color C_ACCENT = {80, 220, 230, 255};
static const SDL_Color C_HIGHLIGHT = {255, 215, 90, 255};

static const SDL_Color PIECE_COLORS[8] = {
    {0, 0, 0, 255},
    {0, 235, 245, 255},
    {255, 220, 40, 255},
    {205, 90, 255, 255},
    {85, 230, 110, 255},
    {255, 80, 90, 255},
    {70, 135, 255, 255},
    {255, 160, 45, 255}
};

static void fillRect(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c)
{
    SDL_Rect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(r, &rect);
}

static void outlineRect(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c)
{
    SDL_Rect rect;
    rect.x = x;
    rect.y = y;
    rect.w = w;
    rect.h = h;
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_RenderDrawRect(r, &rect);
}

static void drawText(SDL_Renderer *r, int x, int y, const char *text, int scale, SDL_Color c)
{
    int cx = x;
    const char *p = text;
    while (p && *p) {
        const FontGlyph *g = fontGlyph(*p++);
        int col, row;
        for (col = 0; col < 5; ++col) {
            for (row = 0; row < 7; ++row) {
                if (g->cols[col] & (1u << row)) {
                    fillRect(r, cx + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
        cx += 6 * scale;
    }
}

static void drawTextCentered(SDL_Renderer *r, int cx, int y, const char *text, int scale, SDL_Color c)
{
    int w = (int)strlen(text) * 6 * scale - scale;
    drawText(r, cx - w / 2, y, text, scale, c);
}

static void drawBlock(SDL_Renderer *r, int px, int py, int type, int ghost)
{
    SDL_Color c = PIECE_COLORS[type >= TETRIS_I && type <= TETRIS_L ? type : 0];
    SDL_Color light, dark;
    if (ghost) {
        SDL_SetRenderDrawColor(r, c.r / 2, c.g / 2, c.b / 2, 255);
        SDL_Rect rect;
        rect.x = px + 3;
        rect.y = py + 3;
        rect.w = CELL - 6;
        rect.h = CELL - 6;
        SDL_RenderDrawRect(r, &rect);
        return;
    }
    fillRect(r, px + 1, py + 1, CELL - 2, CELL - 2, c);
    /* Soft, alpha-blended rim: gives block edges an anti-aliased look and
       becomes genuinely smooth when the 2x AA target is filtered down. */
    {
        SDL_Color edge = c;
        edge.a = 110;
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        fillRect(r, px + 2, py, CELL - 4, 1, edge);
        fillRect(r, px + 2, py + CELL - 1, CELL - 4, 1, edge);
        fillRect(r, px, py + 2, 1, CELL - 4, edge);
        fillRect(r, px + CELL - 1, py + 2, 1, CELL - 4, edge);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    }
    light.r = (unsigned char)(c.r > 200 ? 255 : c.r + 45);
    light.g = (unsigned char)(c.g > 200 ? 255 : c.g + 45);
    light.b = (unsigned char)(c.b > 200 ? 255 : c.b + 45);
    light.a = 255;
    dark.r = (unsigned char)(c.r * 2 / 3);
    dark.g = (unsigned char)(c.g * 2 / 3);
    dark.b = (unsigned char)(c.b * 2 / 3);
    dark.a = 255;
    fillRect(r, px + 1, py + 1, CELL - 2, 3, light);
    fillRect(r, px + 1, py + CELL - 4, CELL - 2, 3, dark);
}

static void drawBoard(SDL_Renderer *r, const Tetris *g)
{
    int cells[4][2];
    int x, y;
    fillRect(r, BOARD_X - 4, BOARD_Y - 4, TETRIS_BOARD_W * CELL + 8, TETRIS_VISIBLE_H * CELL + 8, C_PANEL);
    outlineRect(r, BOARD_X - 4, BOARD_Y - 4, TETRIS_BOARD_W * CELL + 8, TETRIS_VISIBLE_H * CELL + 8, C_ACCENT);

    for (x = 0; x <= TETRIS_BOARD_W; ++x) {
        fillRect(r, BOARD_X + x * CELL - 1, BOARD_Y, 1, TETRIS_VISIBLE_H * CELL, C_GRID);
    }
    for (y = 0; y <= TETRIS_VISIBLE_H; ++y) {
        fillRect(r, BOARD_X, BOARD_Y + y * CELL - 1, TETRIS_BOARD_W * CELL, 1, C_GRID);
    }

    for (y = 2; y < TETRIS_BOARD_H; ++y) {
        for (x = 0; x < TETRIS_BOARD_W; ++x) {
            int v = g->grid[y][x];
            if (v != TETRIS_EMPTY) {
                drawBlock(r, BOARD_X + x * CELL, BOARD_Y + (y - 2) * CELL, v, 0);
            }
        }
    }

    if (!g->gameOver) {
        /* Clip pieces to the board so cells spawning above the visible area
           (including ghost cells) are drawn correctly at the top edge. */
        SDL_Rect clip;
        clip.x = BOARD_X;
        clip.y = BOARD_Y;
        clip.w = TETRIS_BOARD_W * CELL;
        clip.h = TETRIS_VISIBLE_H * CELL;
        SDL_RenderSetClipRect(r, &clip);
        tetris_pieceCells(g->type, g->rot, g->x, g->y, cells);
        for (x = 0; x < 4; ++x) {
            int px = BOARD_X + cells[x][0] * CELL;
            int py = BOARD_Y + (cells[x][1] - 2) * CELL;
            drawBlock(r, px, py, g->type, 0);
        }
        tetris_ghostCells(g, cells);
        for (x = 0; x < 4; ++x) {
            int px = BOARD_X + cells[x][0] * CELL;
            int py = BOARD_Y + (cells[x][1] - 2) * CELL;
            drawBlock(r, px, py, g->type, 1);
        }
        SDL_RenderSetClipRect(r, NULL);
    }
}

static void drawMiniPiece(SDL_Renderer *r, int type, int cx, int cy)
{
    int cells[4][2];
    int minX = 9, maxX = -9, minY = 9, maxY = -9;
    int ox, oy;
    int i;
    if (type < TETRIS_I || type > TETRIS_L) return;
    tetris_pieceCells(type, 0, 0, 0, cells);
    for (i = 0; i < 4; ++i) {
        if (cells[i][0] < minX) minX = cells[i][0];
        if (cells[i][0] > maxX) maxX = cells[i][0];
        if (cells[i][1] < minY) minY = cells[i][1];
        if (cells[i][1] > maxY) maxY = cells[i][1];
    }
    ox = cx - (maxX - minX + 1) * MINI_CELL / 2;
    oy = cy - (maxY - minY + 1) * MINI_CELL / 2;
    for (i = 0; i < 4; ++i) {
        SDL_Color c = PIECE_COLORS[type];
        int px = ox + (cells[i][0] - minX) * MINI_CELL;
        int py = oy + (cells[i][1] - minY) * MINI_CELL;
        fillRect(r, px + 1, py + 1, MINI_CELL - 2, MINI_CELL - 2, c);
    }
}

static void drawHud(SDL_Renderer *r, const Tetris *g)
{
    char buf[32];
    int i;
    drawText(r, 16, 40, "HOLD", 2, C_ACCENT);
    outlineRect(r, 12, 62, 130, 76, C_GRID);
    drawMiniPiece(r, g->hold, 77, 100);

    drawText(r, 16, 158, "SCORE", 2, C_DIM);
    sprintf(buf, "%08d", g->score);
    drawText(r, 16, 180, buf, 2, C_TEXT);

    drawText(r, 16, 226, "LINES", 2, C_DIM);
    sprintf(buf, "%04d", g->lines);
    drawText(r, 16, 248, buf, 2, C_TEXT);

    drawText(r, 16, 294, "LEVEL", 2, C_DIM);
    sprintf(buf, "%02d", g->level);
    drawText(r, 16, 316, buf, 2, C_TEXT);

    drawText(r, 16, 368, tetris_modeName((TetrisMode)g->mode), 1, C_HIGHLIGHT);

    drawText(r, 456, 40, "NEXT", 2, C_ACCENT);
    for (i = 0; i < TETRIS_NEXT_COUNT; ++i) {
        outlineRect(r, 450, 62 + i * 76, 178, 68, C_GRID);
        drawMiniPiece(r, g->next[i], 539, 96 + i * 76);
    }

    drawText(r, 12, 418, "L/R MOVE  Z ROTATE", 1, C_DIM);
    drawText(r, 12, 434, "C HOLD  SPACE DROP", 1, C_DIM);
    drawText(r, 454, 452, "ESC PAUSE", 1, C_DIM);
}

static void dimScreen(SDL_Renderer *r, int alpha)
{
    SDL_Color c;
    c.r = 4;
    c.g = 8;
    c.b = 16;
    c.a = (unsigned char)alpha;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    fillRect(r, 0, 0, VIEW_W, VIEW_H, c);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

static void drawMenu(SDL_Renderer *r, int menuIndex)
{
    static const char *names[] = {"MARATHON", "SPRINT 40", "ZEN"};
    int i;
    dimScreen(r, 205);
    drawTextCentered(r, VIEW_W / 2, 70, "R36S TETRIS", 4, C_ACCENT);
    drawTextCentered(r, VIEW_W / 2, 130, "C + SDL2 PORT", 1, C_DIM);
    for (i = 0; i < 3; ++i) {
        SDL_Color c = (i == menuIndex) ? C_HIGHLIGHT : C_TEXT;
        if (i == menuIndex) {
            drawTextCentered(r, VIEW_W / 2 - 110, 210 + i * 50, ">", 2, c);
        }
        drawTextCentered(r, VIEW_W / 2 + 10, 210 + i * 50, names[i], 2, c);
    }
    drawTextCentered(r, VIEW_W / 2, 400, "UP/DOWN SELECT  ENTER START", 1, C_DIM);
    drawTextCentered(r, VIEW_W / 2, 422, "ARROWS MOVE  Z ROTATE  SPACE DROP", 1, C_DIM);
}

static void drawPause(SDL_Renderer *r)
{
    dimScreen(r, 180);
    drawTextCentered(r, VIEW_W / 2, 210, "PAUSED", 4, C_ACCENT);
    drawTextCentered(r, VIEW_W / 2, 290, "ESC RESUME", 1, C_DIM);
}

static void drawGameOver(SDL_Renderer *r, const Tetris *g)
{
    char buf[32];
    dimScreen(r, 195);
    drawTextCentered(r, VIEW_W / 2, 170, "GAME OVER", 4, C_HIGHLIGHT);
    sprintf(buf, "SCORE %08d", g->score);
    drawTextCentered(r, VIEW_W / 2, 250, buf, 2, C_TEXT);
    sprintf(buf, "LINES %04d", g->lines);
    drawTextCentered(r, VIEW_W / 2, 280, buf, 2, C_TEXT);
    drawTextCentered(r, VIEW_W / 2, 360, "ENTER MENU", 1, C_DIM);
}

void renderFrame(SDL_Renderer *r, const Tetris *g, Screen screen, int menuIndex)
{
    SDL_SetRenderDrawColor(r, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(r);
    drawText(r, 26, 12, "R36S TETRIS", 1, C_ACCENT);
    /* Menu and pause are full-screen overlays: don't show the board behind them. */
    if (screen == SCREEN_PLAY || screen == SCREEN_OVER) {
        drawBoard(r, g);
        drawHud(r, g);
    }
    if (screen == SCREEN_MENU) drawMenu(r, menuIndex);
    if (screen == SCREEN_PAUSE) drawPause(r);
    if (screen == SCREEN_OVER) drawGameOver(r, g);
    /* Present is handled by main.c after the AA downsample (frameEnd). */
}

static void put32(unsigned char *p, unsigned int v)
{
    p[0] = (unsigned char)(v & 0xFF);
    p[1] = (unsigned char)((v >> 8) & 0xFF);
    p[2] = (unsigned char)((v >> 16) & 0xFF);
    p[3] = (unsigned char)((v >> 24) & 0xFF);
}

int renderSaveBmp(SDL_Renderer *r, const char *path)
{
    int w, h, pitch, rowSize, y, x;
    void *pixels;
    unsigned char header[54];
    unsigned char *row;
    FILE *f;
    if (SDL_GetRendererOutputSize(r, &w, &h) < 0) return 0;
    pitch = w * 4;
    rowSize = (w * 3 + 3) & ~3;
    pixels = malloc((size_t)w * h * 4);
    row = malloc((size_t)rowSize);
    if (!pixels || !row) {
        free(pixels);
        free(row);
        return 0;
    }
    if (SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ABGR8888, pixels, pitch) < 0) {
        free(pixels);
        free(row);
        return 0;
    }
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    put32(header + 2, 54 + (unsigned int)rowSize * h);
    put32(header + 10, 54);
    put32(header + 14, 40);
    put32(header + 18, (unsigned int)w);
    put32(header + 22, (unsigned int)h);
    header[26] = 1;
    header[28] = 24;
    put32(header + 34, (unsigned int)rowSize * h);
    f = fopen(path, "wb");
    if (!f) {
        free(pixels);
        free(row);
        return 0;
    }
    fwrite(header, 1, sizeof(header), f);
    for (y = h - 1; y >= 0; --y) {
        unsigned char *src = (unsigned char *)pixels + (size_t)y * pitch;
        for (x = 0; x < w; ++x) {
            row[x * 3 + 0] = src[x * 4 + 2];
            row[x * 3 + 1] = src[x * 4 + 1];
            row[x * 3 + 2] = src[x * 4 + 0];
        }
        fwrite(row, 1, (size_t)rowSize, f);
    }
    fclose(f);
    free(pixels);
    free(row);
    return 1;
}
