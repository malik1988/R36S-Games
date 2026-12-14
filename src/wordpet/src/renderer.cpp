#include "renderer.h"

#include "ascii_font.h"
#include "cjk_font.h"
#include "game.h"
#include "strings.h"
#include "wordbank.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

const double PI = 3.14159265358979323846;
const WordBank *gRenderBank = nullptr;

struct Color {
    unsigned char r, g, b, a;
};

void setColor(SDL_Renderer *r, Color c)
{
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
}

void fillRect(SDL_Renderer *r, int x, int y, int w, int h, Color c)
{
    if (w <= 0 || h <= 0) return;
    SDL_Rect rect{x, y, w, h};
    setColor(r, c);
    SDL_RenderFillRect(r, &rect);
}

void drawRect(SDL_Renderer *r, int x, int y, int w, int h, Color c)
{
    if (w <= 0 || h <= 0) return;
    SDL_Rect rect{x, y, w, h};
    setColor(r, c);
    SDL_RenderDrawRect(r, &rect);
}

void drawLine(SDL_Renderer *r, int x1, int y1, int x2, int y2, Color c)
{
    setColor(r, c);
    SDL_RenderDrawLine(r, x1, y1, x2, y2);
}

void drawThickLine(SDL_Renderer *r, int x1, int y1, int x2, int y2, Color c, int width)
{
    int half = width / 2;
    for (int oy = -half; oy <= half; ++oy) {
        for (int ox = -half; ox <= half; ++ox) {
            SDL_RenderDrawPoint(r, x1 + ox, y1 + oy);
            SDL_RenderDrawPoint(r, x2 + ox, y2 + oy);
        }
    }
    drawLine(r, x1, y1, x2, y2, c);
}

void plotAaPoint(SDL_Renderer *r, int x, int y, Color c, double alpha, bool steep)
{
    if (alpha <= 0.0) return;
    Color p = c;
    p.a = (unsigned char)std::min(255.0, std::max(0.0, c.a * alpha));
    if (steep) fillRect(r, y, x, 1, 1, p);
    else fillRect(r, x, y, 1, 1, p);
}

/* Xiaolin Wu line: one-pixel antialiased strokes for UI outlines and guides. */
void drawAaLine(SDL_Renderer *r, double x0, double y0, double x1, double y1, Color c)
{
    bool steep = std::fabs(y1 - y0) > std::fabs(x1 - x0);
    if (steep) {
        std::swap(x0, y0);
        std::swap(x1, y1);
    }
    if (x0 > x1) {
        std::swap(x0, x1);
        std::swap(y0, y1);
    }
    int xStart = (int)std::floor(x0 + 0.5);
    int xEnd = (int)std::floor(x1 + 0.5);
    double gradient = (x1 == x0) ? 0.0 : (y1 - y0) / (x1 - x0);
    double yStart = y0 + gradient * (xStart - x0);
    for (int x = xStart; x <= xEnd; ++x) {
        double y = yStart + gradient * (x - xStart);
        int iy = (int)std::floor(y);
        double fraction = y - iy;
        plotAaPoint(r, x, iy, c, 1.0 - fraction, steep);
        plotAaPoint(r, x, iy + 1, c, fraction, steep);
    }
}

void fillCircle(SDL_Renderer *r, int cx, int cy, int rx, int ry, Color c)
{
    rx = std::max(1, rx);
    ry = std::max(1, ry);
    for (int dy = -ry; dy <= ry; ++dy) {
        double t = 1.0 - (double)(dy * dy) / (double)(ry * ry);
        if (t < 0.0) continue;
        int dx = (int)(rx * std::sqrt(t));
        fillRect(r, cx - dx, cy + dy, dx * 2 + 1, 1, c);
    }
}

void outlineArc(SDL_Renderer *r, int cx, int cy, int rx, int ry,
                int startDeg, int endDeg, Color c)
{
    int steps = std::max(8, (endDeg - startDeg) / 3);
    double a = startDeg * PI / 180.0;
    double px = cx + rx * std::cos(a);
    double py = cy + ry * std::sin(a);
    for (int i = 1; i <= steps; ++i) {
        a = (startDeg + (endDeg - startDeg) * i / steps) * PI / 180.0;
        double nx = cx + rx * std::cos(a);
        double ny = cy + ry * std::sin(a);
        drawAaLine(r, px, py, nx, ny, c);
        px = nx;
        py = ny;
    }
}

void fillTriangle(SDL_Renderer *r, int x1, int y1, int x2, int y2, int x3, int y3, Color c)
{
    int minY = std::min(y1, std::min(y2, y3));
    int maxY = std::max(y1, std::max(y2, y3));
    for (int y = minY; y <= maxY; ++y) {
        int xs[2];
        int count = 0;
        auto edge = [&](int ax, int ay, int bx, int by) {
            if (ay == by) return;
            int lo = std::min(ay, by);
            int hi = std::max(ay, by);
            if (y < lo || y >= hi) return;
            xs[count++] = ax + (bx - ax) * (y - ay) / (by - ay);
        };
        edge(x1, y1, x2, y2);
        edge(x2, y2, x3, y3);
        edge(x3, y3, x1, y1);
        if (count >= 2) {
            int left = std::min(xs[0], xs[1]);
            int right = std::max(xs[0], xs[1]);
            fillRect(r, left, y, right - left + 1, 1, c);
        }
    }
}

/* Small solid triangle used as the list cursor; the ASCII font has no '>'. */
void drawCursorArrow(SDL_Renderer *r, int x, int y, int size, Color c)
{
    fillTriangle(r, x, y, x + size, y + size / 2, x, y + size, c);
}

void fillRoundRect(SDL_Renderer *r, SDL_Rect rect, int radius, Color c)
{
    radius = std::min(radius, std::min(rect.w, rect.h) / 2);
    fillRect(r, rect.x + radius, rect.y, rect.w - radius * 2, rect.h, c);
    fillRect(r, rect.x, rect.y + radius, rect.w, rect.h - radius * 2, c);
    fillCircle(r, rect.x + radius, rect.y + radius, radius, radius, c);
    fillCircle(r, rect.x + rect.w - 1 - radius, rect.y + radius, radius, radius, c);
    fillCircle(r, rect.x + radius, rect.y + rect.h - 1 - radius, radius, radius, c);
    fillCircle(r, rect.x + rect.w - 1 - radius, rect.y + rect.h - 1 - radius, radius, radius, c);
}

void outlineRoundRect(SDL_Renderer *r, SDL_Rect rect, int radius, Color c)
{
    radius = std::min(radius, std::min(rect.w, rect.h) / 2);
    drawAaLine(r, rect.x + radius, rect.y, rect.x + rect.w - 1 - radius, rect.y, c);
    drawAaLine(r, rect.x + radius, rect.y + rect.h - 1, rect.x + rect.w - 1 - radius, rect.y + rect.h - 1, c);
    drawAaLine(r, rect.x, rect.y + radius, rect.x, rect.y + rect.h - 1 - radius, c);
    drawAaLine(r, rect.x + rect.w - 1, rect.y + radius, rect.x + rect.w - 1, rect.y + rect.h - 1 - radius, c);
    outlineArc(r, rect.x + radius, rect.y + radius, radius, radius, 180, 270, c);
    outlineArc(r, rect.x + rect.w - 1 - radius, rect.y + radius, radius, radius, 270, 360, c);
    outlineArc(r, rect.x + rect.w - 1 - radius, rect.y + rect.h - 1 - radius, radius, radius, 0, 90, c);
    outlineArc(r, rect.x + radius, rect.y + rect.h - 1 - radius, radius, radius, 90, 180, c);
}

char upperAscii(char c)
{
    unsigned char u = (unsigned char)c;
    if (u >= 'a' && u <= 'z') return (char)(u - 'a' + 'A');
    return (char)u;
}

int asciiWidth(const char *text, int scale)
{
    if (!text || !*text) return 0;
    return ((int)std::strlen(text) * 6 - 1) * scale;
}

void drawAscii(SDL_Renderer *r, int x, int y, const char *text, int scale, Color c)
{
    if (!text || !*text) return;
    for (const unsigned char *p = (const unsigned char *)text; *p; ++p) {
        const AsciiGlyph *g = asciiGlyph(upperAscii((char)*p));
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (g->rows[row] & (1 << (4 - col))) {
                    fillRect(r, x + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
        x += 6 * scale;
    }
}

void drawAsciiCentered(SDL_Renderer *r, int cx, int y, const char *text, int scale, Color c)
{
    drawAscii(r, cx - asciiWidth(text, scale) / 2, y, text, scale, c);
}

unsigned decodeUtf8(const unsigned char *s, int *used)
{
    unsigned char c = s[0];
    if (c < 0x80) { *used = 1; return c; }
    if ((c & 0xE0) == 0xC0 && s[1]) {
        *used = 2;
        return ((unsigned)(c & 0x1F) << 6) | (unsigned)(s[1] & 0x3F);
    }
    if ((c & 0xF0) == 0xE0 && s[1] && s[2]) {
        *used = 3;
        return ((unsigned)(c & 0x0F) << 12) | ((unsigned)(s[1] & 0x3F) << 6) |
               (unsigned)(s[2] & 0x3F);
    }
    if ((c & 0xF8) == 0xF0 && s[1] && s[2] && s[3]) {
        *used = 4;
        return ((unsigned)(c & 0x07) << 18) | ((unsigned)(s[1] & 0x3F) << 12) |
               ((unsigned)(s[2] & 0x3F) << 6) | (unsigned)(s[3] & 0x3F);
    }
    *used = 1;
    return '?';
}

const unsigned char *findCjkPixels(unsigned codepoint)
{
    if (gRenderBank) {
        const unsigned char *pluginPixels = wordbankFindGlyph(*gRenderBank, codepoint);
        if (pluginPixels) return pluginPixels;
    }
    for (int i = 0; i < CJK_GLYPH_COUNT; ++i) {
        if (kCjkGlyphs[i].codepoint == codepoint) return kCjkGlyphs[i].pixels;
    }
    return nullptr;
}

int cjkWidth(const char *text, int scale)
{
    int width = 0;
    for (const unsigned char *p = (const unsigned char *)text; *p;) {
        int used = 1;
        unsigned cp = decodeUtf8(p, &used);
        width += (cp < 128 ? 6 : 17) * scale;
        p += used;
    }
    return width > scale ? width - scale : width;
}

int sampleCjkAlpha(const unsigned char *pixels, int dx, int dy, int dstSize)
{
    int x0 = dx * CJK_GLYPH_SIZE / dstSize;
    int y0 = dy * CJK_GLYPH_SIZE / dstSize;
    int x1 = std::max(x0 + 1, (dx + 1) * CJK_GLYPH_SIZE / dstSize);
    int y1 = std::max(y0 + 1, (dy + 1) * CJK_GLYPH_SIZE / dstSize);
    x1 = std::min(x1, CJK_GLYPH_SIZE);
    y1 = std::min(y1, CJK_GLYPH_SIZE);
    int sum = 0;
    int count = 0;
    for (int sy = y0; sy < y1; ++sy) {
        for (int sx = x0; sx < x1; ++sx) {
            sum += pixels[sy * CJK_GLYPH_SIZE + sx];
            ++count;
        }
    }
    return count ? sum / count : 0;
}

void drawCjk(SDL_Renderer *r, int x, int y, const char *text, int scale, Color c)
{
    if (!text || scale <= 0) return;
    int dstSize = 16 * scale;
    for (const unsigned char *p = (const unsigned char *)text; *p;) {
        int used = 1;
        unsigned cp = decodeUtf8(p, &used);
        if (cp < 128) {
            char ascii[2] = {(char)cp, 0};
            drawAscii(r, x, y + 4 * scale, ascii, scale, c);
            x += 6 * scale;
        } else {
            const unsigned char *pixels = findCjkPixels(cp);
            if (pixels) {
                for (int dy = 0; dy < dstSize; ++dy) {
                    for (int dx = 0; dx < dstSize; ++dx) {
                        int alpha = sampleCjkAlpha(pixels, dx, dy, dstSize);
                        if (alpha <= 0) continue;
                        Color pixel{c.r, c.g, c.b,
                                    (unsigned char)((int)c.a * alpha / 255)};
                        fillRect(r, x + dx, y + dy, 1, 1, pixel);
                    }
                }
            }
            x += 17 * scale;
        }
        p += used;
    }
}

void drawCjkCentered(SDL_Renderer *r, int cx, int y, const char *text, int scale, Color c)
{
    drawCjk(r, cx - cjkWidth(text, scale) / 2, y, text, scale, c);
}

Color lerpColor(Color a, Color b, double t)
{
    return Color{
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        255
    };
}

void drawBackground(SDL_Renderer *r, const Game *game)
{
    Color top{12, 18, 44, 255};
    Color bottom{40, 66, 108, 255};
    for (int y = 0; y < VIEW_H; ++y) {
        drawLine(r, 0, y, VIEW_W - 1, y, lerpColor(top, bottom, y / (double)VIEW_H));
    }

    int t = game ? game->animMs : 0;
    for (int i = 0; i < 28; ++i) {
        int sx = (i * 137 + 41) % VIEW_W;
        int sy = (i * 79 + 23) % 260;
        int twinkle = ((t / 450 + i) % 5 == 0) ? 2 : 1;
        fillRect(r, sx, sy, twinkle, twinkle, Color{180, 220, 255, 190});
    }

    fillCircle(r, 70, 405, 190, 82, Color{27, 70, 82, 255});
    fillCircle(r, 310, 425, 230, 76, Color{25, 88, 80, 255});
    fillCircle(r, 600, 412, 180, 90, Color{22, 76, 74, 255});
    fillRect(r, 0, 410, VIEW_W, VIEW_H - 410, Color{24, 68, 56, 255});
    fillCircle(r, 320, 474, 300, 42, Color{58, 92, 66, 255});

    /* A few books on the ground hint at the study theme. */
    fillRect(r, 26, 398, 54, 12, Color{220, 96, 92, 255});
    fillRect(r, 32, 386, 48, 12, Color{96, 165, 250, 255});
    fillRect(r, 38, 374, 42, 12, Color{250, 204, 21, 255});
    drawLine(r, 26, 398, 80, 398, Color{255, 236, 200, 180});
}

void drawSparkle(SDL_Renderer *r, int cx, int cy, Color c)
{
    drawLine(r, cx - 4, cy, cx + 4, cy, c);
    drawLine(r, cx, cy - 4, cx, cy + 4, c);
}

void drawPet(SDL_Renderer *r, const Game *game)
{
    int t = game ? game->animMs : 0;
    int mood = game ? game->petMood : PET_IDLE;
    int bob = 0;
    if (mood == PET_HAPPY) bob = -(int)(std::fabs(std::sin(t / 110.0)) * 10.0);
    else if (mood == PET_SAD) bob = 5;
    else bob = (int)(std::sin(t / 420.0) * 2.0);

    int cx = 545;
    int cy = 350 + bob;
    int level = game ? game->petLevel : 1;
    Color body{86, 217, 199, 255};
    Color bodyDark{42, 154, 145, 255};
    Color belly{204, 255, 239, 255};
    Color ink{22, 39, 54, 255};
    if (level >= 4) body = Color{255, 214, 130, 255};
    else if (level >= 3) body = Color{166, 214, 250, 255};

    fillCircle(r, cx, 412, 48, 9, Color{8, 32, 34, 120});
    if (level >= 4) {
        fillCircle(r, cx - 40, cy + 12, 18, 13, Color{236, 248, 255, 220});
        fillCircle(r, cx + 40, cy + 12, 18, 13, Color{236, 248, 255, 220});
    }

    int wag = (int)(std::sin(t / 150.0) * 12.0);
    drawThickLine(r, cx + 30, cy + 14, cx + 62, cy - 2 + wag, bodyDark, 7);
    drawThickLine(r, cx + 62, cy - 2 + wag, cx + 70, cy - 18 + wag, body, 6);

    fillCircle(r, cx - 15, cy + 36, 12, 7, bodyDark);
    fillCircle(r, cx + 15, cy + 36, 12, 7, bodyDark);
    fillCircle(r, cx, cy + 12, 38, 31, body);
    fillCircle(r, cx, cy + 20, 24, 18, belly);

    fillTriangle(r, cx - 24, cy - 38, cx - 20, cy - 66, cx - 5, cy - 42, body);
    fillTriangle(r, cx + 24, cy - 38, cx + 20, cy - 66, cx + 5, cy - 42, body);
    fillTriangle(r, cx - 20, cy - 42, cx - 18, cy - 58, cx - 10, cy - 43, Color{255, 160, 185, 255});
    fillTriangle(r, cx + 20, cy - 42, cx + 18, cy - 58, cx + 10, cy - 43, Color{255, 160, 185, 255});

    fillCircle(r, cx, cy - 28, 29, 27, body);
    fillCircle(r, cx, cy - 20, 20, 15, belly);
    fillCircle(r, cx - 20, cy - 19, 6, 4, Color{255, 137, 163, 190});
    fillCircle(r, cx + 20, cy - 19, 6, 4, Color{255, 137, 163, 190});

    if (level == 2) {
        fillCircle(r, cx - 8, cy - 56, 6, 5, Color{255, 132, 168, 255});
        fillCircle(r, cx + 8, cy - 56, 6, 5, Color{255, 132, 168, 255});
        fillCircle(r, cx, cy - 56, 3, 3, Color{255, 224, 120, 255});
    } else if (level >= 3) {
        fillTriangle(r, cx - 18, cy - 58, cx - 10, cy - 76, cx - 2, cy - 58,
                     Color{255, 213, 79, 255});
        fillTriangle(r, cx - 2, cy - 58, cx + 8, cy - 80, cx + 18, cy - 58,
                     Color{255, 213, 79, 255});
        fillRect(r, cx - 18, cy - 60, 36, 5, Color{255, 190, 60, 255});
    }

    bool blink = (t % 3200) < 130;
    if (mood == PET_SAD) {
        drawLine(r, cx - 14, cy - 32, cx - 6, cy - 29, ink);
        drawLine(r, cx + 6, cy - 29, cx + 14, cy - 32, ink);
        drawLine(r, cx - 5, cy - 12, cx + 5, cy - 12, ink);
    } else if (blink) {
        drawLine(r, cx - 14, cy - 31, cx - 6, cy - 31, ink);
        drawLine(r, cx + 6, cy - 31, cx + 14, cy - 31, ink);
    } else {
        fillCircle(r, cx - 10, cy - 31, 4, 5, ink);
        fillCircle(r, cx + 10, cy - 31, 4, 5, ink);
        fillCircle(r, cx - 11, cy - 33, 1, 2, Color{255, 255, 255, 255});
        fillCircle(r, cx + 9, cy - 33, 1, 2, Color{255, 255, 255, 255});
        if (mood == PET_HAPPY) {
            drawLine(r, cx - 6, cy - 17, cx, cy - 13, ink);
            drawLine(r, cx, cy - 13, cx + 6, cy - 17, ink);
        } else {
            fillCircle(r, cx, cy - 16, 2, 2, ink);
        }
    }

    if (mood == PET_HAPPY) {
        Color spark{255, 236, 128, 230};
        drawSparkle(r, cx - 48, cy - 46, spark);
        drawSparkle(r, cx + 46, cy - 38, spark);
        drawSparkle(r, cx + 8, cy - 78, spark);
    }

    SDL_Rect bubble{485, 244, 130, 36};
    Color bubbleBorder = mood == PET_HAPPY ? Color{134, 239, 172, 255}
                         : mood == PET_SAD ? Color{255, 153, 153, 255}
                                           : Color{147, 197, 253, 255};
    fillRoundRect(r, bubble, 12, Color{248, 250, 255, 230});
    outlineRoundRect(r, bubble, 12, bubbleBorder);
    fillTriangle(r, 540, 280, 552, 280, 545, 290, Color{248, 250, 255, 230});
    const char *line = mood == PET_HAPPY ? STR_PET_HAPPY
                       : mood == PET_SAD ? STR_PET_SAD
                                         : STR_PET_WAIT;
    if (game && game->levelUp) line = STR_EVOLVE;
    else if (game && game->timedOut) line = STR_TIMEOUT;
    drawCjkCentered(r, bubble.x + bubble.w / 2, bubble.y + 10, line, 1, Color{24, 51, 76, 255});
}

void drawTopBar(SDL_Renderer *r, const Game *game)
{
    fillRect(r, 0, 0, VIEW_W, 54, Color{9, 15, 36, 235});
    drawLine(r, 0, 54, VIEW_W - 1, 54, Color{91, 129, 180, 255});
    int mode = game ? (int)game->mode : MODE_CLASSIC;
    drawAscii(r, 16, 10, gameModeTag(mode), 2, Color{190, 232, 255, 255});

    char extra[48];
    if (mode == MODE_GROW) {
        std::snprintf(extra, sizeof(extra), "HEARTS %02d  LV%d",
                      game ? game->hearts : 0, game ? game->petLevel : 1);
    } else if (mode == MODE_TIMED) {
        std::snprintf(extra, sizeof(extra), "FAST +3  SLOW +1");
    } else if (mode == MODE_COMBO) {
        std::snprintf(extra, sizeof(extra), "COMBO X%d", game ? game->combo : 0);
    } else if (mode == MODE_LISTEN) {
        std::snprintf(extra, sizeof(extra), "LISTEN +1  L/R REPLAY");
    } else if (mode == MODE_FIND) {
        std::snprintf(extra, sizeof(extra), "FIND +1  A MARK  B CLEAR");
    } else {
        std::snprintf(extra, sizeof(extra), "CLASSIC +1 PER HIT");
    }
    drawAscii(r, 16, 36, extra, 1, Color{151, 210, 255, 255});
    if (game && game->bank) {
        drawCjk(r, 300, 35, wordbankName(*game->bank).c_str(), 1,
                Color{255, 226, 150, 255});
    }

    char score[40];
    std::snprintf(score, sizeof(score), "SCORE %03d", game ? game->score : 0);
    drawAsciiCentered(r, 528, 10, score, 2, Color{255, 236, 168, 255});

    int done = game ? game->answered : 0;
    fillRect(r, 430, 40, 190, 8, Color{35, 52, 82, 255});
    fillRect(r, 430, 40, 190 * done / ROUND_QUESTIONS, 8, Color{96, 218, 175, 255});
    drawRect(r, 430, 40, 190, 8, Color{130, 165, 210, 255});
}

SDL_Rect optionRect(int button)
{
    switch (button) {
    case BTN_X: return SDL_Rect{160, 246, 180, 58};
    case BTN_Y: return SDL_Rect{30, 330, 180, 58};
    case BTN_A: return SDL_Rect{290, 330, 180, 58};
    default:    return SDL_Rect{160, 414, 180, 58};
    }
}

Color buttonColor(int button)
{
    switch (button) {
    case BTN_A: return Color{74, 222, 128, 255};
    case BTN_B: return Color{255, 107, 107, 255};
    case BTN_X: return Color{96, 165, 250, 255};
    default:    return Color{250, 204, 21, 255};
    }
}

const char *buttonName(int button)
{
    switch (button) {
    case BTN_A: return "A";
    case BTN_B: return "B";
    case BTN_X: return "X";
    default:    return "Y";
    }
}

bool wrapTwoLines(const char *text, int maxChars, char *line1, char *line2)
{
    if (!text || !*text) return false;
    std::string source(text);
    std::string first;
    std::string second;
    size_t pos = 0;
    while (pos < source.size()) {
        size_t space = source.find(' ', pos);
        std::string word = source.substr(pos, space == std::string::npos ? std::string::npos : space - pos);
        if (word.empty()) {
            if (space == std::string::npos) break;
            pos = space + 1;
            continue;
        }
        std::string candidate = first.empty() ? word : first + " " + word;
        if ((int)candidate.size() <= maxChars) {
            first = candidate;
        } else if (second.empty()) {
            second = word;
        } else {
            if ((int)(second.size() + 1 + word.size()) > maxChars) return false;
            second += " " + word;
        }
        if (space == std::string::npos) break;
        pos = space + 1;
    }
    if (first.empty() || second.empty()) return false;
    std::snprintf(line1, 32, "%s", first.c_str());
    std::snprintf(line2, 32, "%s", second.c_str());
    return true;
}

void drawOption(SDL_Renderer *r, const Game *game, int button)
{
    SDL_Rect rect = optionRect(button);
    bool feedback = game && game->phase == PHASE_FEEDBACK;
    bool showCorrect = feedback && button == game->correctButton;
    bool showWrong = feedback && button == game->selectedButton && !game->correct;
    Color accent = buttonColor(button);
    if (showCorrect) accent = Color{92, 240, 150, 255};
    else if (showWrong) accent = Color{255, 96, 96, 255};

    fillRoundRect(r, rect, 14, Color{17, 28, 58, 246});
    outlineRoundRect(r, rect, 14, accent);

    Color textColor = Color{235, 246, 255, 255};
    if (showCorrect) textColor = Color{174, 255, 198, 255};
    else if (showWrong) textColor = Color{255, 194, 194, 255};

    const char *word = gameOptionWord(game, button);
    if (asciiWidth(word, 2) <= rect.w - 64) {
        int badgeX = rect.x + 27;
        int badgeY = rect.y + rect.h / 2;
        fillCircle(r, badgeX, badgeY, 17, 17, accent);
        drawAsciiCentered(r, badgeX, badgeY - 7, buttonName(button), 2, Color{12, 24, 42, 255});
        drawAsciiCentered(r, rect.x + 116, rect.y + 21, word, 2, textColor);
    } else {
        int cx = rect.x + rect.w / 2;
        fillCircle(r, cx, rect.y + 10, 10, 10, accent);
        drawAsciiCentered(r, cx, rect.y + 7, buttonName(button), 1, Color{12, 24, 42, 255});
        char line1[32];
        char line2[32];
        if (wrapTwoLines(word, 14, line1, line2)) {
            drawAsciiCentered(r, cx, rect.y + 20, line1, 2, textColor);
            drawAsciiCentered(r, cx, rect.y + 38, line2, 2, textColor);
        } else {
            drawAsciiCentered(r, cx, rect.y + 25, word, 1, textColor);
        }
    }

    if (showCorrect) {
        drawAscii(r, rect.x + rect.w - 24, rect.y + 8, "+", 2, Color{174, 255, 198, 255});
    } else if (showWrong) {
        drawAscii(r, rect.x + rect.w - 25, rect.y + 8, "X", 2, Color{255, 194, 194, 255});
    }
}

void drawOptions(SDL_Renderer *r, const Game *game)
{
    Color guide{73, 105, 154, 170};
    drawAaLine(r, 250, 304, 210, 330, guide);
    drawAaLine(r, 250, 304, 320, 330, guide);
    drawAaLine(r, 210, 388, 250, 414, guide);
    drawAaLine(r, 320, 388, 250, 414, guide);
    for (int btn = 0; btn < 4; ++btn) drawOption(r, game, btn);
}

const int FIND_CELL = 32;
const int FIND_ORIGIN_X = 42;
const int FIND_ORIGIN_Y = 186;

bool alignedPath(int ax, int ay, int bx, int by, int *stepX, int *stepY, int *steps)
{
    int dx = bx - ax;
    int dy = by - ay;
    if (dx == 0 && dy == 0) return false;
    if (dx != 0 && dy != 0 && std::abs(dx) != std::abs(dy)) return false;
    *stepX = dx < 0 ? -1 : (dx > 0 ? 1 : 0);
    *stepY = dy < 0 ? -1 : (dy > 0 ? 1 : 0);
    *steps = std::max(std::abs(dx), std::abs(dy)) + 1;
    return true;
}

void drawFindGrid(SDL_Renderer *r, const Game *game)
{
    SDL_Rect panel{FIND_ORIGIN_X - 8, FIND_ORIGIN_Y - 8,
                   FIND_GRID_SIZE * FIND_CELL + 16, FIND_GRID_SIZE * FIND_CELL + 16};
    fillRoundRect(r, panel, 14, Color{15, 26, 54, 235});
    outlineRoundRect(r, panel, 14, Color{76, 113, 160, 255});

    int previewStepX = 0, previewStepY = 0, previewSteps = 0;
    bool hasPreview = game->anchorX >= 0 && alignedPath(game->anchorX, game->anchorY,
                                                        game->cursorX, game->cursorY,
                                                        &previewStepX, &previewStepY,
                                                        &previewSteps);

    for (int y = 0; y < FIND_GRID_SIZE; ++y) {
        for (int x = 0; x < FIND_GRID_SIZE; ++x) {
            SDL_Rect cell{FIND_ORIGIN_X + x * FIND_CELL, FIND_ORIGIN_Y + y * FIND_CELL,
                          FIND_CELL, FIND_CELL};
            bool inPreview = false;
            if (hasPreview) {
                for (int i = 0; i < previewSteps; ++i) {
                    if (game->anchorX + previewStepX * i == x &&
                        game->anchorY + previewStepY * i == y) {
                        inPreview = true;
                        break;
                    }
                }
            }
            bool inTarget = false;
            if (game->phase == PHASE_FEEDBACK) {
                for (int i = 0; i < game->targetLen; ++i) {
                    if (game->targetX + game->targetDx * i == x &&
                        game->targetY + game->targetDy * i == y) {
                        inTarget = true;
                        break;
                    }
                }
            }
            Color fill = inTarget ? Color{34, 96, 70, 255}
                       : inPreview ? Color{38, 70, 108, 255}
                                   : Color{20, 34, 66, 240};
            fillRect(r, cell.x + 1, cell.y + 1, FIND_CELL - 2, FIND_CELL - 2, fill);
            drawRect(r, cell.x + 1, cell.y + 1, FIND_CELL - 2, FIND_CELL - 2,
                     inTarget ? Color{120, 230, 170, 255} : Color{58, 88, 128, 220});

            char letter[2] = {game->grid[y][x], 0};
            Color text = inTarget ? Color{200, 255, 220, 255} : Color{232, 243, 255, 255};
            drawAsciiCentered(r, cell.x + FIND_CELL / 2, cell.y + 9, letter, 2, text);

            if (game->anchorX == x && game->anchorY == y) {
                drawRect(r, cell.x, cell.y, FIND_CELL - 1, FIND_CELL - 1,
                         Color{110, 231, 255, 255});
                drawRect(r, cell.x + 1, cell.y + 1, FIND_CELL - 3, FIND_CELL - 3,
                         Color{110, 231, 255, 255});
            }
            if (game->cursorX == x && game->cursorY == y && game->phase == PHASE_QUIZ) {
                drawRect(r, cell.x, cell.y, FIND_CELL - 1, FIND_CELL - 1,
                         Color{255, 217, 102, 255});
                drawRect(r, cell.x + 1, cell.y + 1, FIND_CELL - 3, FIND_CELL - 3,
                         Color{255, 217, 102, 255});
            }
        }
    }
}

void drawFeedback(SDL_Renderer *r, const Game *game)
{
    if (!game || game->phase != PHASE_FEEDBACK) return;
    Color good = game->correct ? Color{134, 239, 172, 255} : Color{255, 153, 153, 255};
    fillRoundRect(r, SDL_Rect{175, 193, 290, 32}, 10, Color{13, 24, 51, 230});
    outlineRoundRect(r, SDL_Rect{175, 193, 290, 32}, 10, good);
    const char *label = game->levelUp ? STR_EVOLVE
                        : game->timedOut ? STR_TIMEOUT
                        : game->correct ? STR_CORRECT : STR_WRONG;
    char gain[40];
    if (game->correct && game->mode == MODE_GROW) {
        std::snprintf(gain, sizeof(gain), "HEART +2  SCORE +%d", game->lastGain);
    } else if (game->correct) {
        std::snprintf(gain, sizeof(gain), "+%d", game->lastGain);
    } else {
        std::snprintf(gain, sizeof(gain), "+0");
    }
    drawCjkCentered(r, 320, 197, label, 1, good);
    drawAsciiCentered(r, 320, 214, gain, 1, good);
}

void drawSpeaker(SDL_Renderer *r, int cx, int cy, Color c)
{
    fillRect(r, cx - 28, cy - 8, 8, 16, c);
    fillTriangle(r, cx - 20, cy - 8, cx - 20, cy + 8, cx + 6, cy + 20, c);
    fillTriangle(r, cx - 20, cy + 8, cx - 20, cy - 8, cx + 6, cy - 20, c);
    outlineArc(r, cx, cy, 24, 24, -50, 50, c);
    outlineArc(r, cx, cy, 34, 34, -45, 45, c);
}

void drawQuiz(SDL_Renderer *r, const Game *game)
{
    drawTopBar(r, game);
    SDL_Rect prompt{40, 76, 560, 104};
    fillRoundRect(r, prompt, 18, Color{24, 38, 75, 238});
    outlineRoundRect(r, prompt, 18, Color{106, 164, 226, 255});
    if (game->mode == MODE_LISTEN) {
        drawCjkCentered(r, 320, 88, STR_LISTEN_QUESTION, 1, Color{151, 210, 255, 255});
        drawSpeaker(r, 320, 125, Color{255, 245, 210, 255});
        drawAsciiCentered(r, 320, 158, "L / R REPLAY AUDIO", 1, Color{160, 220, 255, 255});
    } else if (game->mode == MODE_FIND) {
        drawCjkCentered(r, 320, 84, STR_FIND_QUESTION, 1, Color{151, 210, 255, 255});
        drawCjkCentered(r, 320, 112, gameMeaning(game), 2, Color{255, 245, 210, 255});
        drawCjkCentered(r, 320, 156, STR_FIND_SUBMIT, 1, Color{150, 190, 225, 255});
    } else {
        drawCjkCentered(r, 320, 88, STR_QUESTION, 1, Color{151, 210, 255, 255});
        drawCjkCentered(r, 320, 120, gameMeaning(game), 2, Color{255, 245, 210, 255});
    }
    drawFeedback(r, game);
    if (game->mode == MODE_FIND) drawFindGrid(r, game);
    else drawOptions(r, game);
}

void drawTitle(SDL_Renderer *r)
{
    SDL_Rect card{100, 100, 380, 260};
    fillRoundRect(r, card, 22, Color{18, 31, 66, 240});
    outlineRoundRect(r, card, 22, Color{103, 218, 210, 255});
    drawCjkCentered(r, 290, 134, STR_TITLE, 3, Color{190, 255, 238, 255});
    drawCjkCentered(r, 290, 196, STR_SUBTITLE, 2, Color{255, 232, 168, 255});
    drawAsciiCentered(r, 290, 245, "PRESS A TO CHOOSE MODE", 2, Color{232, 243, 255, 255});
    drawAsciiCentered(r, 290, 283, "ABXY ANSWER  START MENU  SELECT MENU", 1,
                      Color{151, 189, 224, 255});
}

void drawBankSelect(SDL_Renderer *r, const Game *game,
                    const BankChoice *choices, int choiceCount)
{
    SDL_Rect card{50, 60, 440, 392};
    fillRoundRect(r, card, 22, Color{18, 31, 66, 244});
    outlineRoundRect(r, card, 22, Color{103, 218, 210, 255});
    drawCjkCentered(r, 270, 74, STR_BANK_SELECT, 2, Color{190, 255, 238, 255});
    if (game) {
        drawCjkCentered(r, 270, 112, gameModeName(game->mode), 1, Color{255, 226, 150, 255});
    }

    if (choiceCount <= 0) {
        drawCjkCentered(r, 270, 220, STR_BANK_EMPTY, 2, Color{255, 153, 153, 255});
    } else {
        int visible = std::min(choiceCount, 6);
        for (int i = 0; i < visible; ++i) {
            SDL_Rect row{70, 138 + i * 44, 400, 40};
            bool selected = game && game->bankIndex == i;
            fillRoundRect(r, row, 10,
                          selected ? Color{32, 66, 104, 250} : Color{20, 35, 70, 230});
            outlineRoundRect(r, row, 10,
                             selected ? Color{255, 217, 102, 255} : Color{76, 113, 160, 255});
            if (selected) drawCursorArrow(r, row.x + 10, row.y + 14, 14,
                                          Color{255, 217, 102, 255});

            const WordBank *savedBank = gRenderBank;
            if (choices[i].bank) gRenderBank = choices[i].bank;
            drawCjkCentered(r, row.x + 150, row.y + 4, choices[i].name, 2,
                            selected ? Color{255, 240, 190, 255} : Color{210, 232, 255, 255});
            gRenderBank = savedBank;

            char count[32];
            std::snprintf(count, sizeof(count), "%d %s", choices[i].count,
                          choices[i].count == 1 ? "WORD" : "WORDS");
            drawAscii(r, row.x + row.w - 12 - asciiWidth(count, 1), row.y + 16, count, 1,
                      selected ? Color{160, 235, 255, 255} : Color{137, 169, 207, 255});
        }
    }
    drawAsciiCentered(r, 270, 414, "UP DOWN SELECT  A OK  B BACK", 1,
                      Color{151, 189, 224, 255});
}

void drawModeSelect(SDL_Renderer *r, const Game *game)
{
    SDL_Rect card{50, 50, 440, 398};
    fillRoundRect(r, card, 22, Color{18, 31, 66, 244});
    outlineRoundRect(r, card, 22, Color{103, 218, 210, 255});
    drawCjkCentered(r, 270, 64, STR_MODE_SELECT, 2, Color{190, 255, 238, 255});

    for (int i = 0; i < MODE_COUNT; ++i) {
        SDL_Rect row{70, 104 + i * 46, 400, 42};
        bool selected = game && game->menuIndex == i;
        bool available = !game || gameModeAvailable(game, i);
        Color fill = selected ? Color{32, 66, 104, 250} : Color{20, 35, 70, 230};
        Color border = selected ? Color{255, 217, 102, 255} : Color{76, 113, 160, 255};
        if (!available) {
            fill = Color{18, 29, 54, 220};
            border = Color{62, 78, 105, 255};
        }
        fillRoundRect(r, row, 12, fill);
        outlineRoundRect(r, row, 12, border);
        if (selected) drawCursorArrow(r, row.x + 10, row.y + 14, 14,
                                      available ? Color{255, 217, 102, 255}
                                                : Color{112, 124, 145, 255});
        Color nameColor = !available ? Color{112, 126, 148, 255}
                         : selected ? Color{255, 240, 190, 255}
                                    : Color{210, 232, 255, 255};
        drawCjkCentered(r, row.x + 150, row.y + 5, gameModeName(i), 2, nameColor);
        if (!available) {
            const char *note = (i == MODE_LISTEN) ? "NO AUDIO" : "NO WORDS";
            drawAscii(r, row.x + row.w - 12 - asciiWidth(note, 1), row.y + 16, note, 1,
                      Color{112, 126, 148, 255});
        }
    }

    const char *desc = gameModeDescription(game ? game->menuIndex : MODE_CLASSIC);
    drawCjkCentered(r, 270, 392, desc, 1, Color{160, 220, 255, 255});
    drawAsciiCentered(r, 270, 418, "UP DOWN SELECT  A NEXT  B BACK", 1,
                      Color{151, 189, 224, 255});
}

void drawResult(SDL_Renderer *r, const Game *game)
{
    SDL_Rect card{72, 112, 406, 254};
    fillRoundRect(r, card, 22, Color{18, 31, 66, 242});
    outlineRoundRect(r, card, 22, Color{250, 204, 21, 255});
    drawCjkCentered(r, 275, 138, STR_RESULT, 2, Color{255, 238, 170, 255});
    drawCjkCentered(r, 275, 170, gameModeName(game->mode), 2, Color{160, 220, 255, 255});

    char line[64];
    std::snprintf(line, sizeof(line), "SCORE %03d", game->score);
    drawAsciiCentered(r, 275, 206, line, 2, Color{190, 255, 222, 255});

    if (game->mode == MODE_GROW) {
        std::snprintf(line, sizeof(line), "HEARTS %02d  LV%d", game->hearts, game->petLevel);
    } else if (game->mode == MODE_COMBO) {
        std::snprintf(line, sizeof(line), "BEST COMBO %d", game->bestCombo);
    } else if (game->mode == MODE_TIMED) {
        std::snprintf(line, sizeof(line), "SPEED BONUS UP TO +3");
    } else if (game->mode == MODE_LISTEN) {
        std::snprintf(line, sizeof(line), "AUDIO ROUND COMPLETE");
    } else if (game->mode == MODE_FIND) {
        std::snprintf(line, sizeof(line), "WORD FIND COMPLETE");
    } else {
        std::snprintf(line, sizeof(line), "STEADY +1 PER ANSWER");
    }
    drawAsciiCentered(r, 275, 238, line, 1, Color{200, 224, 255, 255});
    drawCjkCentered(r, 275, 262, STR_RETRY, 2, Color{255, 236, 180, 255});
    drawAsciiCentered(r, 275, 296, "A MODES   B QUIT", 1, Color{164, 199, 232, 255});
}

void drawExitMenu(SDL_Renderer *r, const Game *game)
{
    fillRect(r, 0, 0, VIEW_W, VIEW_H, Color{4, 9, 24, 190});
    SDL_Rect card{160, 100, 320, 280};
    fillRoundRect(r, card, 20, Color{18, 31, 66, 248});
    outlineRoundRect(r, card, 20, Color{147, 197, 253, 255});
    drawCjkCentered(r, 320, 116, STR_MENU_TITLE, 2, Color{190, 255, 238, 255});

    const char *items[MENU_ACTION_COUNT] = {
        STR_MENU_RESUME, STR_MENU_RESTART, STR_MENU_QUIT
    };
    for (int i = 0; i < MENU_ACTION_COUNT; ++i) {
        SDL_Rect row{186, 172 + i * 56, 268, 46};
        bool selected = game && game->pauseMenuIndex == i;
        fillRoundRect(r, row, 10,
                      selected ? Color{34, 73, 112, 250} : Color{20, 35, 70, 235});
        outlineRoundRect(r, row, 10,
                         selected ? Color{255, 217, 102, 255} : Color{76, 113, 160, 255});
        if (selected) drawCursorArrow(r, row.x + 10, row.y + 16, 14,
                                      Color{255, 217, 102, 255});
        drawCjkCentered(r, row.x + row.w / 2, row.y + 7, items[i],
                        2, selected ? Color{255, 240, 190, 255} : Color{206, 228, 255, 255});
    }
    drawAsciiCentered(r, 320, 348, "UP DOWN MOVE  A OK  B BACK", 1,
                      Color{151, 189, 224, 255});
}

} // namespace

void renderFrame(SDL_Renderer *renderer, const Game *game, const WordBank *bank,
                 const BankChoice *choices, int choiceCount)
{
    if (!renderer || !game) return;
    gRenderBank = bank;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    drawBackground(renderer, game);
    drawPet(renderer, game);

    switch (game->phase) {
    case PHASE_TITLE:
        drawTitle(renderer);
        break;
    case PHASE_BANK_SELECT:
        drawBankSelect(renderer, game, choices, choiceCount);
        break;
    case PHASE_MODE_SELECT:
        drawModeSelect(renderer, game);
        break;
    case PHASE_QUIZ:
    case PHASE_FEEDBACK:
        drawQuiz(renderer, game);
        break;
    case PHASE_RESULT:
        drawResult(renderer, game);
        break;
    }

    if (game->menuOpen) drawExitMenu(renderer, game);
}
