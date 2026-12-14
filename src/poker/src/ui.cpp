#include "ui.h"

#include "cards.h"
#include "combo.h"
#include "ddz.h"
#include "scale.h"
#include "sj.h"
#include "text.h"

#include <SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

const TextColor C_TEXT = {238, 241, 230};
const TextColor C_DIM = {166, 186, 172};
const TextColor C_FAINT = {105, 126, 112};
const TextColor C_GOLD = {242, 200, 104};
const TextColor C_RED = {228, 92, 92};
const TextColor C_GREEN = {124, 214, 158};
const TextColor C_WHITE = {250, 248, 240};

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

void fillRectRaw(SDL_Renderer *r, int px, int py, int pw, int ph, SDL_Color c)
{
    if (pw <= 0 || ph <= 0 || c.a == 0) return;
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
    SDL_Rect rect;
    rect.x = px;
    rect.y = py;
    rect.w = pw;
    rect.h = ph;
    SDL_RenderFillRect(r, &rect);
}

void fillRectColor(SDL_Renderer *r, int x, int y, int w, int h, SDL_Color c)
{
    fillRectRaw(r, x * gPixScale, y * gPixScale, w * gPixScale, h * gPixScale, c);
}

void fillCircleSolid(SDL_Renderer *r, int cx, int cy, int radius, SDL_Color c)
{
    if (radius <= 0) return;
    cx *= gPixScale;
    cy *= gPixScale;
    radius *= gPixScale;
    for (int dy = -radius; dy <= radius; ++dy) {
        int half = (int)std::sqrt((double)radius * radius - (double)dy * dy);
        fillRectRaw(r, cx - half, cy + dy, half * 2 + 1, 1, c);
    }
}

/* Disc clipped to an inclusive logical rect; used by fillRoundRect so that
   every pixel of a translucent rounded rect is blended exactly once. */
void fillDiscClipped(SDL_Renderer *r, int cx, int cy, int radius, SDL_Color c,
                     int minX, int maxX, int minY, int maxY)
{
    if (radius <= 0) return;
    cx *= gPixScale;
    cy *= gPixScale;
    radius *= gPixScale;
    int lox = minX * gPixScale;
    int hix = (maxX + 1) * gPixScale - 1;
    int loy = minY * gPixScale;
    int hiy = (maxY + 1) * gPixScale - 1;
    for (int dy = -radius; dy <= radius; ++dy) {
        int yy = cy + dy;
        if (yy < loy || yy > hiy) continue;
        int half = (int)std::sqrt((double)radius * radius - (double)dy * dy);
        int x0 = cx - half;
        int x1 = cx + half;
        if (x0 < lox) x0 = lox;
        if (x1 > hix) x1 = hix;
        if (x0 > x1) continue;
        fillRectRaw(r, x0, yy, x1 - x0 + 1, 1, c);
    }
}

void fillRoundRect(SDL_Renderer *r, int x, int y, int w, int h, int radius,
                   SDL_Color c)
{
    if (radius < 2) radius = 2;
    if (w <= radius * 2 || h <= radius * 2) {
        fillRectColor(r, x, y, w, h, c);
        return;
    }
    int R = radius;
    /* Tile the rect so that translucent fills are blended exactly once. */
    fillRectColor(r, x + R, y, w - 2 * R, h, c);
    fillRectColor(r, x, y + R, R, h - 2 * R, c);
    fillRectColor(r, x + w - R, y + R, R, h - 2 * R, c);
    fillDiscClipped(r, x + R, y + R, R, c, x, x + R - 1, y, y + R - 1);
    fillDiscClipped(r, x + w - 1 - R, y + R, R, c, x + w - R, x + w - 1, y,
                    y + R - 1);
    fillDiscClipped(r, x + R, y + h - 1 - R, R, c, x, x + R - 1, y + h - R,
                    y + h - 1);
    fillDiscClipped(r, x + w - 1 - R, y + h - 1 - R, R, c, x + w - R, x + w - 1,
                    y + h - R, y + h - 1);
}

void frameRoundRect(SDL_Renderer *r, int x, int y, int w, int h, int radius,
                    SDL_Color border, SDL_Color fill, int thickness)
{
    if (thickness < 1) thickness = 1;
    if (w <= thickness * 2 || h <= thickness * 2) return;
    fillRoundRect(r, x, y, w, h, radius, border);
    int innerRadius = radius - thickness;
    if (innerRadius < 2) innerRadius = 2;
    fillRoundRect(r, x + thickness, y + thickness, w - thickness * 2,
                  h - thickness * 2, innerRadius, fill);
}

int edgeX(int x1, int y1, int x2, int y2, int y)
{
    if (y2 == y1) return x1;
    return x1 + (x2 - x1) * (y - y1) / (y2 - y1);
}

void fillTriangle(SDL_Renderer *r, int x1, int y1, int x2, int y2, int x3, int y3,
                  SDL_Color c)
{
    x1 *= gPixScale;
    y1 *= gPixScale;
    x2 *= gPixScale;
    y2 *= gPixScale;
    x3 *= gPixScale;
    y3 *= gPixScale;
    if (y1 > y2) { int t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    if (y2 > y3) { int t = x2; x2 = x3; x3 = t; t = y2; y2 = y3; y3 = t; }
    if (y1 > y2) { int t = x1; x1 = x2; x2 = t; t = y1; y1 = y2; y2 = t; }
    if (y1 == y3) return;
    for (int y = y1; y <= y3; ++y) {
        int xa = edgeX(x1, y1, x3, y3, y);
        int xb;
        if (y < y2) xb = edgeX(x1, y1, x2, y2, y);
        else xb = edgeX(x2, y2, x3, y3, y);
        if (xa > xb) { int t = xa; xa = xb; xb = t; }
        fillRectRaw(r, xa, y, xb - xa + 1, 1, c);
    }
}

void drawSuit(SDL_Renderer *r, int suit, int cx, int cy, int size, SDL_Color c)
{
    if (size < 4) size = 4;
    switch (suit) {
    case SUIT_HEART:
        fillCircleSolid(r, cx - size / 4, cy - size / 8, size / 4, c);
        fillCircleSolid(r, cx + size / 4, cy - size / 8, size / 4, c);
        fillTriangle(r, cx - size / 2, cy - size / 8, cx + size / 2,
                     cy - size / 8, cx, cy + size / 2, c);
        break;
    case SUIT_DIAMOND:
        fillTriangle(r, cx, cy - size / 2, cx + size / 2, cy, cx, cy + size / 2, c);
        fillTriangle(r, cx, cy - size / 2, cx - size / 2, cy, cx, cy + size / 2, c);
        break;
    case SUIT_SPADE:
        fillTriangle(r, cx, cy - size / 2, cx - size / 2, cy + size / 8,
                     cx + size / 2, cy + size / 8, c);
        fillCircleSolid(r, cx - size / 4, cy + size / 8, size / 4, c);
        fillCircleSolid(r, cx + size / 4, cy + size / 8, size / 4, c);
        fillRectColor(r, cx - size / 12, cy + size / 6, size / 6, size / 3, c);
        fillRectColor(r, cx - size / 3, cy + size / 2 - 2, size * 2 / 3, 3, c);
        break;
    default:
        fillCircleSolid(r, cx, cy - size / 5, size / 4, c);
        fillCircleSolid(r, cx - size / 4, cy + size / 8, size / 4, c);
        fillCircleSolid(r, cx + size / 4, cy + size / 8, size / 4, c);
        fillRectColor(r, cx - size / 12, cy + size / 6, size / 6, size / 3, c);
        fillRectColor(r, cx - size / 3, cy + size / 2 - 2, size * 2 / 3, 3, c);
        break;
    }
}

bool isRedSuit(int suit)
{
    return suit == SUIT_HEART || suit == SUIT_DIAMOND;
}

SDL_Color suitColor(int suit)
{
    return isRedSuit(suit) ? rgba(202, 44, 58, 255) : rgba(38, 40, 48, 255);
}

/* Soft shadow for a single standalone card. */
void drawCardShadow(SDL_Renderer *r, int x, int y, int w, int h)
{
    fillRoundRect(r, x + 2, y + 3, w, h, 5, rgba(0, 0, 0, 70));
}

/* One shadow under a whole row/fan of overlapping cards. */
void drawFanShadow(SDL_Renderer *r, int x, int y, int w, int h)
{
    fillRoundRect(r, x + 1, y + 2, w + 3, h + 3, 6, rgba(0, 0, 0, 70));
}

void drawCardBack(SDL_Renderer *r, int x, int y, int w, int h)
{
    fillRoundRect(r, x, y, w, h, 4, rgba(148, 38, 48, 255));
    SDL_Color inner = rgba(96, 24, 34, 255);
    fillRoundRect(r, x + 1, y + 1, w - 2, h - 2, 3, inner);
    frameRoundRect(r, x + 3, y + 3, w - 6, h - 6, 3,
                   rgba(226, 184, 128, 110), inner, 1);
    SDL_Color dot = rgba(210, 96, 104, 70);
    for (int yy = y + 6; yy < y + h - 5; yy += 6) {
        for (int xx = x + 6; xx < x + w - 5; xx += 6) {
            if (((xx + yy) / 6) & 1) fillRectColor(r, xx, yy, 2, 2, dot);
        }
    }
}

void drawCardFace(SDL_Renderer *r, int x, int y, int w, int h, Card c,
                  bool highlight, bool dim, bool level)
{
    if (highlight) {
        fillRoundRect(r, x - 2, y - 2, w + 4, h + 4, 6,
                      rgba(255, 212, 110, 255));
    }
    if (level) {
        fillRoundRect(r, x - 1, y - 1, w + 2, h + 2, 5,
                      rgba(232, 186, 74, 255));
    }
    fillRoundRect(r, x, y, w, h, 4, rgba(64, 60, 55, 255));
    fillRoundRect(r, x + 1, y + 1, w - 2, h - 2, 3, rgba(250, 248, 240, 255));

    int rankSize = w >= 40 ? 14 : w >= 30 ? 12 : 9;
    int suitSize = (w < h ? w : h) / 2 - 4;
    if (suitSize < 5) suitSize = 5;
    int suit = cardSuit(c);
    int rank = cardRank(c);
    SDL_Color sc = suitColor(suit);

    if (cardIsJoker(c)) {
        SDL_Color jc = c.id == 53 ? rgba(202, 44, 58, 255) : rgba(38, 40, 48, 255);
        textDraw(r, x + 2, y + 1, c.id == 53 ? "大" : "小", rankSize,
                 TextColor{jc.r, jc.g, jc.b});
        if (w >= 34) {
            textDrawCenter(r, x + w / 2, y + h / 2 - 12, "王", 22,
                           TextColor{jc.r, jc.g, jc.b});
        } else {
            textDrawCenter(r, x + w / 2, y + h / 2 - 6, "王", 10,
                           TextColor{jc.r, jc.g, jc.b});
        }
    } else {
        SDL_Color rt = suitColor(suit);
        textDraw(r, x + 2, y + 1, rankText(rank), rankSize,
                 TextColor{rt.r, rt.g, rt.b});
        drawSuit(r, suit, x + w / 2, y + h / 2 + 3, suitSize, sc);
        if (w >= 30) drawSuit(r, suit, x + w - 8, y + h - 9, 7, sc);
    }

    if (level) {
        fillCircleSolid(r, x + w - 6, y + 6, 3, rgba(232, 186, 74, 255));
    }
    if (dim) {
        fillRoundRect(r, x, y, w, h, 4, rgba(6, 12, 9, 145));
    }
}

void drawPill(SDL_Renderer *r, int x, int y, int w, int h, bool selected,
              bool disabled)
{
    SDL_Color fill = selected ? rgba(40, 86, 64, 240) : rgba(14, 40, 30, 220);
    if (disabled) fill = rgba(12, 24, 19, 200);
    SDL_Color border = selected ? rgba(242, 200, 104, 255)
                                : rgba(80, 118, 96, 180);
    frameRoundRect(r, x, y, w, h, 6, border, fill, selected ? 2 : 1);
}

void drawPillText(SDL_Renderer *r, int cx, int y, const char *text, int size,
                  TextColor color)
{
    int tw = textWidth(text, size);
    fillRoundRect(r, cx - tw / 2 - 10, y - 3, tw + 20, size + 10, 6,
                  rgba(6, 16, 12, 170));
    textDrawCenter(r, cx, y, text, size, color);
}

int handWidth(int n, int w, int step)
{
    if (n <= 0) return 0;
    return w + (n - 1) * step;
}

void drawDdzBackFan(SDL_Renderer *r, int x, int y, int n, int alignRight)
{
    if (n <= 0) return;
    int count = n > 10 ? 10 : n;
    int w = 22;
    int step = 8;
    int total = handWidth(count, w, step);
    int sx = alignRight ? x - total : x;
    drawFanShadow(r, sx, y, total, 30);
    for (int i = 0; i < count; ++i) drawCardBack(r, sx + i * step, y, w, 30);
}

void drawBackdrop(SDL_Renderer *r, bool dark)
{
    SDL_Color top = dark ? rgba(8, 14, 20, 255) : rgba(8, 30, 22, 255);
    SDL_Color bottom = dark ? rgba(20, 34, 30, 255) : rgba(24, 80, 54, 255);
    for (int y = 0; y < VIEW_H; y += 4) {
        int h = (y + 4 <= VIEW_H) ? 4 : VIEW_H - y;
        fillRectColor(r, 0, y, VIEW_W, h, mixColor(top, bottom, y, VIEW_H));
    }
}

void drawTablePanel(SDL_Renderer *r, int x, int y, int w, int h)
{
    frameRoundRect(r, x, y, w, h, 22, rgba(196, 164, 96, 90),
                   rgba(12, 52, 36, 255), 1);
    frameRoundRect(r, x + 6, y + 6, w - 12, h - 12, 16,
                   rgba(196, 164, 96, 30), rgba(0, 0, 0, 0), 1);
}

void drawTopBar(SDL_Renderer *r, const char *title, const char *mid,
                const char *right)
{
    fillRectColor(r, 0, 0, VIEW_W, 30, rgba(5, 16, 12, 220));
    fillRectColor(r, 0, 29, VIEW_W, 1, rgba(196, 164, 96, 90));
    textDraw(r, 12, 7, title, 16, C_GOLD);
    if (mid) textDrawCenter(r, VIEW_W / 2, 8, mid, 14, C_TEXT);
    if (right) textDrawRight(r, VIEW_W - 12, 8, right, 14, C_GOLD);
}

void drawMessageLine(SDL_Renderer *r, int y, const char *text, TextColor color)
{
    if (!text || !text[0]) return;
    drawPillText(r, VIEW_W / 2, y, text, 14, color);
}

void drawPageTab(SDL_Renderer *r, int cx, int y, const char *text, bool active)
{
    textDrawCenter(r, cx, y, text, 16, active ? C_GOLD : C_FAINT);
    int tw = textWidth(text, 16);
    if (active) fillRectColor(r, cx - tw / 2, y + 20, tw, 2, rgba(242, 200, 104, 255));
}

void drawTurnUnderline(SDL_Renderer *r, int x, int y, int w)
{
    fillRectColor(r, x, y, w, 2, rgba(242, 200, 104, 255));
}

} // namespace

void renderMenu(SDL_Renderer *r, int menuIndex)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    drawBackdrop(r, true);

    static const char *titles[3] = {"斗地主", "升级", "玩法说明"};
    static const char *subs[3] = {"三人 · 叫分抢地主 · 炸弹翻倍",
                                  "四人两队 · 亮主扣底 · 打级过A",
                                  "规则与按键说明"};

    textDrawCenter(r, VIEW_W / 2, 48, "扑克牌桌", 44, C_GOLD);
    textDrawCenter(r, VIEW_W / 2, 100, "斗地主 · 升级", 16, C_DIM);

    Card left;
    left.id = 12; /* A of spades */
    Card right;
    right.id = 53;
    drawCardFace(r, 30, 44, 40, 56, left, false, false, false);
    drawCardFace(r, 570, 44, 40, 56, right, false, false, false);

    for (int i = 0; i < 3; ++i) {
        int x = 150;
        int y = 146 + i * 88;
        int w = 340;
        int h = 74;
        bool selected = menuIndex == i;
        frameRoundRect(r, x, y, w, h, 10,
                       selected ? rgba(242, 200, 104, 255)
                                : rgba(70, 112, 90, 180),
                       selected ? rgba(28, 78, 56, 245)
                                : rgba(14, 44, 33, 235),
                       selected ? 2 : 1);
        if (selected) fillRectColor(r, x, y + 12, 4, h - 24, rgba(242, 200, 104, 255));
        textDraw(r, x + 22, y + 9, titles[i], 22, selected ? C_GOLD : C_TEXT);
        textDraw(r, x + 22, y + 42, subs[i], 12, selected ? C_DIM : C_FAINT);

        int iconX = x + w - 78;
        if (i == 0) {
            Card a, b;
            a.id = 26;  /* 2 of clubs */
            b.id = 53;
            drawFanShadow(r, iconX, y + 16, 44, 38);
            drawCardFace(r, iconX, y + 16, 26, 38, a, false, false, false);
            drawCardFace(r, iconX + 18, y + 16, 26, 38, b, false, false, false);
        } else if (i == 1) {
            drawFanShadow(r, iconX, y + 16, 44, 38);
            drawCardBack(r, iconX, y + 16, 26, 38);
            drawCardBack(r, iconX + 18, y + 16, 26, 38);
        } else {
            frameRoundRect(r, iconX + 4, y + 16, 38, 38, 6,
                           rgba(196, 164, 96, 180), rgba(18, 52, 38, 255), 1);
            textDrawCenter(r, iconX + 23, y + 24, "?", 20, C_GOLD);
        }
    }

    textDrawCenter(r, VIEW_W / 2, 426, "↑↓ 选择 · A 进入 · START 退出", 12, C_FAINT);
}

void renderDdz(SDL_Renderer *r, const Ddz *d)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    drawBackdrop(r, false);
    drawTablePanel(r, 18, 32, 604, 332);

    char mid[96];
    if (d->phase == DDZ_BID) {
        if (d->highestBid > 0)
            std::snprintf(mid, sizeof(mid), "叫分 · 当前最高 %d 分", d->highestBid);
        else
            std::snprintf(mid, sizeof(mid), "叫分中");
    } else if (d->landlord >= 0) {
        std::snprintf(mid, sizeof(mid), "底分 %d · 倍数 %d", d->bidValue,
                      d->multiplier);
    } else {
        std::snprintf(mid, sizeof(mid), "发牌");
    }
    char right[64];
    std::snprintf(right, sizeof(right), "积分 %+d", d->score);
    drawTopBar(r, "斗地主", mid, right);

    /* Bottom cards. */
    textDrawCenter(r, 320, 31, "底牌", 12, C_DIM);
    drawFanShadow(r, 320 - 3 * 30 - 4, 44, 3 * 30 - 2, 42);
    for (int i = 0; i < 3; ++i) {
        int bx = 320 - 3 * 30 - 4 + i * 32;
        if (d->landlord >= 0)
            drawCardFace(r, bx, 44, 30, 42, d->bottom[i], false, false, false);
        else
            drawCardBack(r, bx, 44, 30, 42);
    }

    /* Opponent seats. */
    for (int seat = 1; seat <= 2; ++seat) {
        bool left = seat == 1;
        int anchor = left ? 26 : VIEW_W - 26;
        bool active = (d->phase == DDZ_BID && d->bidTurn == seat) ||
                      (d->phase == DDZ_PLAY && d->turn == seat);
        char name[32];
        std::snprintf(name, sizeof(name), "%s", ddzSeatName(seat));
        char role[16];
        std::snprintf(role, sizeof(role), "%s",
                      d->landlord >= 0 ? (d->landlord == seat ? "地主" : "农民")
                                       : "等待");
        char count[32];
        std::snprintf(count, sizeof(count), "%d 张", d->counts[seat]);

        if (left) {
            textDraw(r, anchor, 76, name, 16, active ? C_GOLD : C_TEXT);
            textDraw(r, anchor, 98, role, 12,
                     d->landlord == seat ? C_GOLD : C_GREEN);
            textDraw(r, anchor, 116, count, 12, C_DIM);
            if (active) drawTurnUnderline(r, anchor, 94, textWidth(name, 16));
            drawDdzBackFan(r, anchor, 136, d->counts[seat], 0);
        } else {
            textDrawRight(r, anchor, 76, name, 16, active ? C_GOLD : C_TEXT);
            textDrawRight(r, anchor, 98, role, 12,
                          d->landlord == seat ? C_GOLD : C_GREEN);
            textDrawRight(r, anchor, 116, count, 12, C_DIM);
            if (active)
                drawTurnUnderline(r, anchor - textWidth(name, 16), 94,
                                  textWidth(name, 16));
            drawDdzBackFan(r, anchor, 136, d->counts[seat], 1);
        }
    }

    /* Played cards for each seat. */
    for (int seat = 0; seat < 3; ++seat) {
        int cx = seat == 1 ? 172 : seat == 2 ? 468 : 320;
        int y = seat == 0 ? 254 : 178;
        int maxW = seat == 0 ? 300 : 190;
        const DdzPlay *sp = &d->seatPlay[seat];
        if (sp->n > 0) {
            int w = 32;
            int h = 46;
            int step = w + 4;
            if (sp->n > 1) {
                step = (maxW - w) / (sp->n - 1);
                if (step > w + 4) step = w + 4;
                if (step < 8) step = 8;
            }
            int total = handWidth(sp->n, w, step);
            int sx = cx - total / 2;
            bool best = d->last.n > 0 && d->lastOwner == seat;
            drawFanShadow(r, sx, y, total, h);
            for (int i = 0; i < sp->n; ++i)
                drawCardFace(r, sx + i * step, y, w, h, sp->cards[i], best,
                             false, false);
            textDrawCenter(r, cx, y + h + 2, comboName(sp->combo.type), 12,
                           best ? C_GOLD : C_DIM);
        } else if (d->action[seat] == 2) {
            textDrawCenter(r, cx, y + 14, "不要", 16, C_FAINT);
        }
    }

    const char *context = NULL;
    const char *controls = NULL;
    char contextBuf[128];
    if (d->phase == DDZ_BID) {
        if (d->bidTurn == 0) {
            context = "轮到你叫分";
            controls = "←→ 选分 · A 确认 · B 不叫";
        } else {
            std::snprintf(contextBuf, sizeof(contextBuf), "等待 %s 叫分…",
                          ddzSeatName(d->bidTurn));
            context = contextBuf;
        }
    } else if (d->phase == DDZ_PLAY) {
        if (d->turn == 0) {
            context = "请选择要出的牌";
            controls = "A 选牌 · Y 出牌 · X 提示 · B 不要";
        } else {
            std::snprintf(contextBuf, sizeof(contextBuf), "等待 %s 出牌…",
                          ddzSeatName(d->turn));
            context = contextBuf;
        }
    } else if (d->phase == DDZ_REDEAL) {
        context = "三家都不叫，正在重新发牌…";
    } else if (d->phase == DDZ_OVER) {
        context = "本局结束";
        controls = "A 再来一局 · B 返回菜单";
    }

    if (d->messageTimer > 0 && d->message[0])
        drawMessageLine(r, 344, d->message, C_GOLD);
    else if (context && !(d->phase == DDZ_BID && d->bidTurn == 0))
        drawMessageLine(r, 344, context, C_DIM);

    char player[64];
    std::snprintf(player, sizeof(player), "你 · %s · %d 张",
                  d->landlord >= 0 ? (d->landlord == 0 ? "地主" : "农民") : "手牌",
                  d->counts[0]);
    textDraw(r, 16, 458, player, 12, C_DIM);
    if (controls) textDrawRight(r, VIEW_W - 16, 458, controls, 12, C_FAINT);

    /* Hand. */
    int n = d->counts[0];
    if (n > 0) {
        int w = 42;
        int h = 58;
        int step = 30;
        if (n > 1) {
            step = (VIEW_W - 28 - w) / (n - 1);
            if (step > 30) step = 30;
            if (step < 16) step = 16;
        }
        int total = handWidth(n, w, step);
        int start = (VIEW_W - total) / 2;
        int baseY = 394;
        drawFanShadow(r, start, baseY, total, h);
        /* Draw in natural left-to-right order: a raised (selected) card sits
           12px above its neighbour, so every card's own corner rank stays
           visible instead of being covered by a later "on top" card. */
        for (int i = 0; i < n; ++i) {
            bool sel = d->selected[i] != 0;
            int x = start + i * step;
            int y = baseY - (sel ? 12 : 0);
            bool cursor = i == d->cursor && d->phase == DDZ_PLAY;
            if (cursor) {
                fillRoundRect(r, x - 2, y - 2, w + 4, h + 4, 6,
                              rgba(242, 200, 104, 255));
            }
            drawCardFace(r, x, y, w, h, d->hands[0][i], sel, false, false);
            if (cursor) {
                fillTriangle(r, x + w / 2 - 6, y - 8, x + w / 2 + 6, y - 8,
                             x + w / 2, y - 1, rgba(242, 200, 104, 255));
            }
        }
    }

    /* Bid panel. */
    if (d->phase == DDZ_BID && d->bidTurn == 0) {
        frameRoundRect(r, 170, 222, 300, 116, 10,
                       rgba(242, 200, 104, 160), rgba(8, 22, 16, 235), 1);
        textDrawCenter(r, 320, 234, "轮到你叫分", 18, C_GOLD);
        char high[64];
        std::snprintf(high, sizeof(high), "当前最高：%d 分", d->highestBid);
        textDrawCenter(r, 320, 258, high, 12, C_DIM);
        static const char *labels[4] = {"不叫", "1 分", "2 分", "3 分"};
        int startX = 184;
        for (int i = 0; i < 4; ++i) {
            bool disabled = i > 0 && i <= d->highestBid;
            bool selected = d->bidCursor == i;
            drawPill(r, startX + i * 68, 282, 60, 32, selected, disabled);
            textDrawCenter(r, startX + i * 68 + 30, 289, labels[i], 14,
                           disabled ? C_FAINT : (selected ? C_GOLD : C_TEXT));
        }
    }

    if (d->phase == DDZ_OVER) {
        fillRectColor(r, 0, 0, VIEW_W, VIEW_H, rgba(4, 10, 8, 190));
        frameRoundRect(r, 150, 118, 340, 258, 12, rgba(242, 200, 104, 200),
                       rgba(10, 30, 22, 245), 2);

        textDrawCenter(r, 320, 136, d->humanWin ? "你赢了" : "你输了", 28,
                       d->humanWin ? C_GOLD : C_RED);
        const char *spring = d->spring == 1 ? "春天 ×2" :
                             d->spring == 2 ? "反春天 ×2" : "";
        char line[96];
        std::snprintf(line, sizeof(line), "地主：%s    底分 %d    倍数 %d",
                      ddzSeatName(d->landlord), d->bidValue, d->multiplier);
        textDrawCenter(r, 320, 180, line, 14, C_DIM);
        if (spring[0]) {
            std::snprintf(line, sizeof(line), "%s", spring);
            textDrawCenter(r, 320, 204, line, 14, C_GOLD);
        }
        std::snprintf(line, sizeof(line), "本局 %+d 分    总积分 %d",
                      d->humanWin ? d->points : -d->points, d->score);
        textDrawCenter(r, 320, 228, line, 16, C_TEXT);
        textDrawCenter(r, 320, 334, "A 再来一局 · B 返回菜单", 12, C_FAINT);
    }
}

void renderSj(SDL_Renderer *r, const Sj *s)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    drawBackdrop(r, false);
    drawTablePanel(r, 18, 32, 604, 332);

    char left[96];
    std::snprintf(left, sizeof(left), "升级 · 打 %s", rankText(s->levelRank));

    char mid[96];
    std::snprintf(mid, sizeof(mid), "我方 %d · 对方 %d", s->teamLevel[0],
                  s->teamLevel[1]);
    char right[64];
    std::snprintf(right, sizeof(right), "守方 %d/80", s->defensePoints);
    drawTopBar(r, left, mid, right);

    if (s->trumpSuit >= 0 && s->trumpSuit <= 3) {
        drawSuit(r, s->trumpSuit, 20, 45, 12, suitColor(s->trumpSuit));
        char tb[32];
        std::snprintf(tb, sizeof(tb), "主 %s", suitName(s->trumpSuit));
        textDraw(r, 32, 38, tb, 12, C_GOLD);
    } else if (s->trumpSuit == 4) {
        textDraw(r, 12, 38, "主牌 无主", 12, C_DIM);
    } else {
        textDraw(r, 12, 38, "主牌 未亮", 12, C_DIM);
    }

    /* Bottom cards (top right). */
    if (s->bottomCount > 0 && s->phase != SJ_OVER) {
        textDrawRight(r, VIEW_W - 16, 38, "底牌", 12, C_DIM);
        int stripTotal = 16 + (s->bottomCount - 1) * 8;
        drawFanShadow(r, VIEW_W - 22 - stripTotal, 52, stripTotal, 24);
        for (int i = 0; i < s->bottomCount; ++i) {
            int bx = VIEW_W - 22 - (8 - i) * 8;
            if (s->revealBottom)
                drawCardFace(r, bx, 52, 16, 24, s->bottom[i], false, false,
                             cardRank(s->bottom[i]) == s->levelRank);
            else
                drawCardBack(r, bx, 52, 16, 24);
        }
    }

    /* North seat: partner. */
    bool northActive = (s->phase == SJ_DECLARE && s->declCurrentSeat == 2) ||
                       (s->phase == SJ_PLAY && s->turn == 2);
    textDrawCenter(r, 320, 34, "北家 · 队友", 14,
                   northActive ? C_GOLD : C_TEXT);
    if (s->dealerSeat == 2) textDrawRight(r, 408, 36, "庄", 12, C_GOLD);
    char northCount[32];
    std::snprintf(northCount, sizeof(northCount), "%d 张", s->counts[2]);
    textDrawCenter(r, 320, 52, northCount, 12, C_DIM);
    {
        int count = s->counts[2] > 12 ? 12 : s->counts[2];
        int w = 18;
        int step = 7;
        int total = handWidth(count, w, step);
        int sx = 320 - total / 2;
        drawFanShadow(r, sx, 66, total, 26);
        for (int i = 0; i < count; ++i) drawCardBack(r, sx + i * step, 66, w, 26);
    }

    /* West and east seats. */
    for (int seat = 1; seat <= 3; seat += 2) {
        bool west = seat == 1;
        int x = west ? 14 : VIEW_W - 14;
        bool active = (s->phase == SJ_DECLARE && s->declCurrentSeat == seat) ||
                      (s->phase == SJ_PLAY && s->turn == seat);
        char name[32];
        std::snprintf(name, sizeof(name), "%s · 对手", sjSeatName(seat));
        char count[32];
        std::snprintf(count, sizeof(count), "%d 张", s->counts[seat]);
        if (west) {
            textDraw(r, x, 118, name, 12, active ? C_GOLD : C_TEXT);
            if (s->dealerSeat == seat) textDraw(r, x, 102, "庄", 12, C_GOLD);
            textDraw(r, x, 134, count, 12, C_DIM);
            int backs = s->counts[seat] > 9 ? 9 : s->counts[seat];
            drawFanShadow(r, x, 150, 22, 30 + (backs - 1) * 7);
            for (int i = 0; i < backs; ++i) drawCardBack(r, x, 150 + i * 7, 22, 30);
        } else {
            textDrawRight(r, x, 118, name, 12, active ? C_GOLD : C_TEXT);
            if (s->dealerSeat == seat) textDrawRight(r, x, 102, "庄", 12, C_GOLD);
            textDrawRight(r, x, 134, count, 12, C_DIM);
            int backs = s->counts[seat] > 9 ? 9 : s->counts[seat];
            drawFanShadow(r, x - 22, 150, 22, 30 + (backs - 1) * 7);
            for (int i = 0; i < backs; ++i)
                drawCardBack(r, x - 22, 150 + i * 7, 22, 30);
        }
    }

    /* Trick cards, only while a trick is actually on the table. */
    static const int trickX[4] = {301, 211, 301, 391};
    static const int trickY[4] = {240, 190, 140, 190};
    const int cw = 38;
    const int ch = 54;
    if (s->phase == SJ_PLAY || s->phase == SJ_TRICK_HOLD) {
        for (int seat = 0; seat < 4; ++seat) {
            int x = trickX[seat];
            int y = trickY[seat];
            if (s->played[seat]) {
                bool winner = s->phase == SJ_TRICK_HOLD && s->trickWinner == seat;
                drawCardShadow(r, x, y, cw, ch);
                drawCardFace(r, x, y, cw, ch, s->trick[seat], winner, false,
                             cardRank(s->trick[seat]) == s->levelRank);
            } else {
                SDL_Color slotFill = rgba(8, 30, 22, 130);
                frameRoundRect(r, x, y, cw, ch, 5, rgba(140, 170, 150, 70),
                               slotFill, 1);
                if (s->phase == SJ_PLAY && s->turn == seat) {
                    frameRoundRect(r, x, y, cw, ch, 5,
                                   rgba(242, 200, 104, 150), slotFill, 2);
                }
            }
        }

        char trickInfo[64];
        if (s->phase == SJ_TRICK_HOLD)
            std::snprintf(trickInfo, sizeof(trickInfo), "本墩 %d 分",
                          s->trickPoints);
        else
            std::snprintf(trickInfo, sizeof(trickInfo), "第 %d 墩",
                          s->tricksPlayed + 1);
        textDrawCenter(r, 320, 212, trickInfo, 12, C_DIM);
    }

    /* Message line and hand. */
    const char *primary = NULL;
    char primaryBuf[128];
    if (s->phase == SJ_DECLARE) {
        if (s->declCurrentSeat == 0) {
            primary = "轮到你亮主";
        } else {
            std::snprintf(primaryBuf, sizeof(primaryBuf), "等待 %s 亮主…",
                          sjSeatName(s->declCurrentSeat));
            primary = primaryBuf;
        }
    } else if (s->phase == SJ_BURY) {
        if (s->dealerSeat == 0) {
            std::snprintf(primaryBuf, sizeof(primaryBuf), "扣底：已选 %d / 8",
                          s->selectedCount);
            primary = primaryBuf;
        } else {
            primary = "庄家正在扣底…";
        }
    } else if (s->phase == SJ_PLAY) {
        if (s->turn == 0) {
            int cat = sjLedCategory(s);
            if (cat >= 0) {
                bool hasCat = false;
                for (int i = 0; i < s->counts[0]; ++i) {
                    Card c = s->hands[0][i];
                    bool match = cat == 4 ? sjIsTrump(s, c) : cardSuit(c) == cat;
                    if (match) hasCat = true;
                }
                if (hasCat)
                    std::snprintf(primaryBuf, sizeof(primaryBuf), "本墩必须跟%s",
                                  cat == 4 ? "主牌" : suitName(cat));
                else
                    std::snprintf(primaryBuf, sizeof(primaryBuf), "你已缺门，可任意出牌");
            } else {
                std::snprintf(primaryBuf, sizeof(primaryBuf), "你先出牌，可选任意一张");
            }
            primary = primaryBuf;
        } else {
            std::snprintf(primaryBuf, sizeof(primaryBuf), "等待 %s 出牌…",
                          sjSeatName(s->turn));
            primary = primaryBuf;
        }
    } else if (s->phase == SJ_TRICK_HOLD) {
        std::snprintf(primaryBuf, sizeof(primaryBuf), "%s 赢墩，得 %d 分",
                      sjSeatName(s->trickWinner), s->trickPoints);
        primary = primaryBuf;
    }

    bool buryCounter = s->phase == SJ_BURY && s->dealerSeat == 0;
    if (buryCounter && primary)
        drawMessageLine(r, 300, primary, C_GOLD);
    else if (s->messageTimer > 0 && s->message[0])
        drawMessageLine(r, 300, s->message, C_GOLD);
    else if (primary)
        drawMessageLine(r, 300, primary, C_DIM);

    /* Hand: two rows. */
    int n = s->counts[0];
    if (n > 0) {
        int w = 40;
        int h = 54;
        int step = 26;
        int topN = (n + 1) / 2;
        int topTotal = handWidth(topN, w, step);
        int botTotal = handWidth(n - topN, w, step);
        drawFanShadow(r, (VIEW_W - topTotal) / 2, 330, topTotal, h);
        if (n - topN > 0)
            drawFanShadow(r, (VIEW_W - botTotal) / 2, 386, botTotal, h);
        unsigned char legal[SJ_MAX_HAND];
        bool humanPlay = s->phase == SJ_PLAY && s->turn == 0;
        for (int i = 0; i < n; ++i) {
            legal[i] = humanPlay ? (sjLegalCard(s, 0, i) ? 1 : 0) : 1;
        }
        /* Natural order so a raised card never hides its neighbour's rank. */
        for (int i = 0; i < n; ++i) {
            bool sel = s->selected[i] != 0;
            int row = i < topN ? 0 : 1;
            int indexInRow = row == 0 ? i : i - topN;
            int rowN = row == 0 ? topN : n - topN;
            int total = handWidth(rowN, w, step);
            int sx = (VIEW_W - total) / 2;
            int x = sx + indexInRow * step;
            int y = (row == 0 ? 330 : 386) - (sel ? 8 : 0);
            bool active = (s->phase == SJ_PLAY || s->phase == SJ_BURY) &&
                          i == s->cursor;
            if (active) {
                fillRoundRect(r, x - 2, y - 2, w + 4, h + 4, 6,
                              rgba(242, 200, 104, 255));
            }
            drawCardFace(r, x, y, w, h, s->hands[0][i], sel, false,
                         cardRank(s->hands[0][i]) == s->levelRank);
            if (!legal[i]) {
                fillRoundRect(r, x, y, w, h, 4, rgba(6, 12, 9, 150));
            }
            if (active) {
                fillTriangle(r, x + w / 2 - 6, y - 8, x + w / 2 + 6, y - 8,
                             x + w / 2, y - 1, rgba(242, 200, 104, 255));
            }
        }
    }

    /* HUD line. */
    char you[64];
    std::snprintf(you, sizeof(you), "你 · %s · %d 张",
                  s->dealerSeat == 0 ? "我方庄" : "我方守", s->counts[0]);
    textDraw(r, 12, 446, you, 12, C_GOLD);
    const char *ctrl = "←→ 选牌";
    if (s->phase == SJ_BURY && s->dealerSeat == 0)
        ctrl = "A 选牌 · Y 扣底 · B 清空";
    else if (s->phase == SJ_DECLARE && s->declCurrentSeat == 0)
        ctrl = "↑↓ 选择 · A 确认 · B 不亮";
    else if (s->phase == SJ_PLAY && s->turn == 0)
        ctrl = "A 出牌 · X 提示 · ←→ 选牌";
    textDrawRight(r, VIEW_W - 12, 446, ctrl, 12, C_FAINT);

    /* Declaration panel. */
    if (s->phase == SJ_DECLARE && s->declCurrentSeat == 0 &&
        s->declOptionCount > 1) {
        int count = s->declOptionCount;
        int boxW = count * 94 + 60;
        if (boxW < 300) boxW = 300;
        if (boxW > 520) boxW = 520;
        int boxH = 112;
        int boxX = (VIEW_W - boxW) / 2;
        int boxY = 176;
        frameRoundRect(r, boxX, boxY, boxW, boxH, 10,
                       rgba(242, 200, 104, 180), rgba(8, 22, 16, 240), 1);
        textDrawCenter(r, 320, boxY + 10, "亮主：选择主牌花色", 18, C_GOLD);

        int pw = 88;
        int gap = 6;
        int total = count * pw + (count - 1) * gap;
        int px = (VIEW_W - total) / 2;
        for (int i = 0; i < count; ++i) {
            int x = px + i * (pw + gap);
            bool sel = s->declCursor == i;
            drawPill(r, x, boxY + 42, pw, 58, sel, false);
            int suit = s->declOptions[i];
            if (suit >= 0) {
                drawSuit(r, suit, x + pw / 2, boxY + 62, 20, suitColor(suit));
                textDrawCenter(r, x + pw / 2, boxY + 80, suitName(suit), 12,
                               sel ? C_GOLD : C_TEXT);
            } else {
                textDrawCenter(r, x + pw / 2, boxY + 70, "不亮", 14,
                               sel ? C_GOLD : C_DIM);
            }
        }
    }

    if (s->phase == SJ_OVER) {
        fillRectColor(r, 0, 0, VIEW_W, VIEW_H, rgba(4, 10, 8, 195));
        frameRoundRect(r, 140, 104, 360, 286, 12, rgba(242, 200, 104, 200),
                       rgba(10, 30, 22, 245), 2);

        bool humanWin = s->lastWinTeam == 0;
        textDrawCenter(r, 320, 124, humanWin ? "我方获胜" : "对方获胜", 26,
                       humanWin ? C_GOLD : C_RED);

        char line[128];
        std::snprintf(line, sizeof(line), "守方得 %d 分", s->lastPoints);
        textDrawCenter(r, 320, 166, line, 16, C_TEXT);

        if (s->lastPoints >= 80) {
            std::snprintf(line, sizeof(line), "守方上台，升 %d 级", s->lastDelta);
        } else {
            std::snprintf(line, sizeof(line), "庄家守庄，升 %d 级",
                          s->lastDelta);
        }
        textDrawCenter(r, 320, 194, line, 14, C_DIM);

        std::snprintf(line, sizeof(line), "我方 %d 级 · 对方 %d 级",
                      s->teamLevel[0], s->teamLevel[1]);
        textDrawCenter(r, 320, 220, line, 16, C_TEXT);

        if (s->matchOver) {
            std::snprintf(line, sizeof(line), "过 A！比赛结束");
            textDrawCenter(r, 320, 252, line, 18,
                           s->winnerTeam == 0 ? C_GOLD : C_RED);
        }

        int labelY = s->matchOver ? 278 : 254;
        if (s->bottomCount > 0) {
            textDrawCenter(r, 320, labelY, "底牌", 12, C_DIM);
            int cardY = labelY + 14;
            int total = 24 + (s->bottomCount - 1) * 26;
            int sx = (VIEW_W - total) / 2;
            for (int i = 0; i < s->bottomCount; ++i) {
                drawCardShadow(r, sx + i * 26, cardY, 24, 36);
                drawCardFace(r, sx + i * 26, cardY, 24, 36, s->bottom[i],
                             false, false,
                             cardRank(s->bottom[i]) == s->levelRank);
            }
        }

        if (s->matchOver) {
            textDrawCenter(r, 320, 356, "A 新比赛 · B 返回菜单", 12, C_FAINT);
        } else {
            textDrawCenter(r, 320, 356, "A 下一局 · B 返回菜单", 12, C_FAINT);
        }
    }
}

void renderRules(SDL_Renderer *r, int page)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    drawBackdrop(r, true);

    textDrawCenter(r, VIEW_W / 2, 22, "玩法说明", 28, C_GOLD);
    drawPageTab(r, 280, 62, "斗地主", page == 0);
    drawPageTab(r, 360, 62, "升级", page == 1);

    static const char *ddzLines[] = {
        "【目标】先把手牌出完。地主一人对两名农民。",
        "【叫分】依次叫 1/2/3 分，最高者当地主，拿 3 张底牌。",
        "【牌型】单张、对子、三张、三带一/二、顺子（5 张起）、",
        "        连对（3 对起）、飞机、四带二、炸弹、王炸。",
        "【大小】同牌型比点数；3 最小，2 最大，王炸最大。",
        "【炸弹】每出一个炸弹/王炸，倍数翻一倍；春天再翻倍。",
        "【操作】←→ 选牌，A 选/取消，Y 出牌，X 提示，B 清空；",
        "        没选牌时按 B 为不要，START 暂停。",
        "",
        "计分：本局得分 = 底分 × 倍数 × 10，胜方加分。",
    };
    static const char *sjLines[] = {
        "【目标】四人两队，你与北家一队，打级牌先过 A 者胜。",
        "【牌张】两副牌，每人 25 张，庄家另扣 8 张底牌。",
        "【主牌】级牌、大小王和亮主花色都是主牌，主牌最大。",
        "【亮主】持有某花色级牌即可亮该花色；无人亮主则无主。",
        "【扣底】庄家从手牌选 8 张扣入底牌（本作不计算抠底）。",
        "【跟牌】每墩出一张，有本门花色必须跟，否则可任意出。",
        "【得分】5 计 5 分，10 和 K 各计 10 分，由守方赢墩收取。",
        "【升级】守方满 80 分上台并按分升级；庄家方守庄也升级。",
        "【操作】←→ 选牌，A 出牌/选牌，X 提示，Y 扣底，B 清空，",
        "        START 暂停。",
        "",
        "底牌分不参与计算；过 A 后整场比赛结束。",
    };

    const char **lines = page == 0 ? ddzLines : sjLines;
    int count = page == 0 ? (int)(sizeof(ddzLines) / sizeof(ddzLines[0]))
                          : (int)(sizeof(sjLines) / sizeof(sjLines[0]));
    int y = 102;
    for (int i = 0; i < count; ++i) {
        textDraw(r, 44, y, lines[i], 14, C_TEXT);
        y += 24;
    }

    textDrawCenter(r, VIEW_W / 2, 446, "← → 切换 · B 返回", 12, C_FAINT);
}

void renderPause(SDL_Renderer *r, const char *title, int pauseIndex)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    fillRectColor(r, 0, 0, VIEW_W, VIEW_H, rgba(4, 8, 6, 190));
    frameRoundRect(r, 165, 112, 310, 250, 12, rgba(242, 200, 104, 190),
                   rgba(10, 30, 22, 248), 2);
    textDrawCenter(r, 320, 126, title, 22, C_GOLD);

    static const char *items[4] = {"继续游戏", "重新开始", "返回主菜单", "退出游戏"};
    for (int i = 0; i < 4; ++i) {
        int y = 178 + i * 40;
        bool selected = pauseIndex == i;
        if (selected) {
            fillRoundRect(r, 190, y - 4, 260, 32, 6, rgba(40, 86, 64, 240));
            fillRectColor(r, 190, y - 4, 3, 32, rgba(242, 200, 104, 255));
        }
        textDrawCenter(r, 320, y, items[i], 18, selected ? C_TEXT : C_DIM);
    }
    textDrawCenter(r, 320, 342, "A 确认 · START 继续", 12, C_FAINT);
}

static void put32(unsigned char *p, unsigned int v)
{
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

bool uiSaveBmp(SDL_Renderer *r, const char *path)
{
    if (!r || !path) return false;
    int w = 0, h = 0;
    if (SDL_GetRendererOutputSize(r, &w, &h) < 0 || w <= 0 || h <= 0) return false;
    const int pitch = w * 4;
    unsigned char *pixels = (unsigned char *)std::malloc((size_t)w * h * 4);
    const int rowSize = (w * 3 + 3) & ~3;
    unsigned char *row = (unsigned char *)std::malloc((size_t)rowSize);
    if (!pixels || !row) {
        std::free(pixels);
        std::free(row);
        return false;
    }
    if (SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ABGR8888, pixels, pitch) < 0) {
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
