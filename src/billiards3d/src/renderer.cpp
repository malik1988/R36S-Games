#include "renderer.h"

#include "billiards.h"
#include "font.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

struct Color {
    unsigned char r, g, b, a;
};

struct Vec3 {
    double x, y, z;
};

struct Point {
    double x, y, depth;
    bool ok;
};

const double FOCAL = 660.0;
const double CAM_EYE_X = -0.45;
const double CAM_EYE_Y = -2.35;
const double CAM_EYE_Z = 2.05;

Vec3 gEye, gForward, gRight, gUp;
double gFocal = FOCAL;
/* Table geometry of the current scene, refreshed every frame. */
double gTableLen = TABLE_LEN;
double gTableWidth = TABLE_WIDTH;
double gPocketRadius = POCKET_RADIUS;

Vec3 sub(Vec3 a, Vec3 b) { return Vec3{a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Vec3 normalize3(Vec3 v)
{
    double l = std::sqrt(dot(v, v));
    if (l < 1e-9) return Vec3{0.0, 0.0, 0.0};
    return Vec3{v.x / l, v.y / l, v.z / l};
}

Vec3 cross3(Vec3 a, Vec3 b)
{
    return Vec3{a.y * b.z - a.z * b.y,
                a.z * b.x - a.x * b.z,
                a.x * b.y - a.y * b.x};
}

void setupCamera(const Game *g)
{
    double yaw = g->viewYaw;
    double cs = std::cos(yaw);
    double sn = std::sin(yaw);
    /* Keep the whole table framed for every table size by matching the eye
       distance to the table length. */
    double s = g->tableLen / TABLE_LEN;
    double ex = CAM_EYE_X * s * cs - CAM_EYE_Y * s * sn;
    double ey = CAM_EYE_X * s * sn + CAM_EYE_Y * s * cs;

    Vec3 target{0.0, 0.0, 0.0};
    if (g->focusView) {
        Vec2 cue = g->balls[0].p;
        target = Vec3{cue.x, cue.y, BALL_RADIUS * 2.0};
        ex = cue.x + ex * 0.45;
        ey = cue.y + ey * 0.45;
    }
    gEye = Vec3{ex, ey, g->focusView ? 1.05 * s : CAM_EYE_Z * s};
    gFocal = FOCAL * (g->focusView ? 1.8 : g->zoom);

    Vec3 worldUp{0.0, 0.0, 1.0};
    gForward = normalize3(sub(target, gEye));
    gRight = normalize3(cross3(gForward, worldUp));
    gUp = cross3(gRight, gForward);
}

Point project(Vec3 p)
{
    Vec3 d = sub(p, gEye);
    double depth = dot(d, gForward);
    if (depth < 0.05) return Point{0.0, 0.0, depth, false};
    double vx = dot(d, gRight);
    double vy = dot(d, gUp);
    return Point{VIEW_W * 0.5 + gFocal * vx / depth,
                 VIEW_H * 0.5 - gFocal * vy / depth,
                 depth, true};
}

Point project2(double x, double y, double z)
{
    return project(Vec3{x, y, z});
}

void setColor(SDL_Renderer *r, Color c)
{
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
}

Color rgb(uint32_t value, unsigned char a = 255)
{
    return Color{(unsigned char)((value >> 16) & 0xffu),
                 (unsigned char)((value >> 8) & 0xffu),
                 (unsigned char)(value & 0xffu), a};
}

void fillRect(SDL_Renderer *r, int x, int y, int w, int h, Color c)
{
    SDL_Rect rect{x, y, w, h};
    setColor(r, c);
    SDL_RenderFillRect(r, &rect);
}

void line2(SDL_Renderer *r, double x1, double y1, double x2, double y2, Color c, int width = 1)
{
    setColor(r, c);
    if (width <= 1) {
        SDL_RenderDrawLine(r, (int)x1, (int)y1, (int)x2, (int)y2);
        return;
    }
    double dx = x2 - x1;
    double dy = y2 - y1;
    double len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-6) {
        SDL_RenderDrawLine(r, (int)x1, (int)y1, (int)x2, (int)y2);
        return;
    }
    double px = -dy / len;
    double py = dx / len;
    for (int i = -(width / 2); i <= width / 2; ++i) {
        double ox = px * i;
        double oy = py * i;
        SDL_RenderDrawLine(r, (int)(x1 + ox), (int)(y1 + oy),
                           (int)(x2 + ox), (int)(y2 + oy));
    }
}

void fillPoly(SDL_Renderer *r, const Point *pts, int count, Color c)
{
    if (count < 3) return;
    double minY = 1e9, maxY = -1e9;
    for (int i = 0; i < count; ++i) {
        if (!pts[i].ok) return;
        if (pts[i].y < minY) minY = pts[i].y;
        if (pts[i].y > maxY) maxY = pts[i].y;
    }
    int y0 = (int)std::ceil(minY);
    int y1 = (int)std::floor(maxY);
    if (y1 < y0) return;
    int xs[16];
    for (int y = y0; y <= y1; ++y) {
        double scan = y + 0.5;
        int n = 0;
        for (int i = 0; i < count; ++i) {
            Point a = pts[i];
            Point b = pts[(i + 1) % count];
            if ((a.y <= scan && b.y > scan) || (b.y <= scan && a.y > scan)) {
                double t = (scan - a.y) / (b.y - a.y);
                double x = a.x + t * (b.x - a.x);
                if (n < 16) xs[n++] = (int)x;
            }
        }
        std::sort(xs, xs + n);
        for (int i = 0; i + 1 < n; i += 2) {
            if (xs[i + 1] > xs[i]) line2(r, xs[i], y, xs[i + 1], y, c);
        }
    }
}

void fillQuad(SDL_Renderer *r, Point a, Point b, Point c, Point d, Color color)
{
    Point pts[4] = {a, b, c, d};
    fillPoly(r, pts, 4, color);
}

void drawEllipse(SDL_Renderer *r, double cx, double cy, double rx, double ry,
                 Color c, bool filled)
{
    if (rx < 0.4 || ry < 0.4) return;
    setColor(r, c);
    int yMax = (int)std::ceil(ry);
    for (int y = -yMax; y <= yMax; ++y) {
        double t = 1.0 - (double)(y * y) / (ry * ry);
        if (t < 0.0) continue;
        double dx = rx * std::sqrt(t);
        int yy = (int)(cy + y);
        if (filled) {
            SDL_RenderDrawLine(r, (int)(cx - dx), yy, (int)(cx + dx), yy);
        } else {
            SDL_RenderDrawPoint(r, (int)(cx - dx), yy);
            SDL_RenderDrawPoint(r, (int)(cx + dx), yy);
        }
    }
}

/* Ball sprites are baked once per (ball, pixel diameter) with a small software
   Blinn-Phong pass and a 2x2 coverage mask, then blitted 1:1. Baking at the
   exact display size keeps the edges anti-aliased without any scaling filter,
   and the per-frame cost drops to one alpha blit per ball. */
const int SPRITE_CACHE = 64;

struct BallSprite {
    int num;
    Uint32 color;
    int diameter;
    SDL_Texture *tex;
    Uint32 stamp;
};

BallSprite gSprites[SPRITE_CACHE];
SDL_Renderer *gSpriteOwner = nullptr;
Uint32 gSpriteClock = 0;

void resetBallSprites()
{
    for (int i = 0; i < SPRITE_CACHE; ++i) {
        if (gSprites[i].tex) SDL_DestroyTexture(gSprites[i].tex);
        gSprites[i].tex = nullptr;
        gSprites[i].num = -1;
        gSprites[i].color = 0;
        gSprites[i].diameter = 0;
        gSprites[i].stamp = 0;
    }
    gSpriteOwner = nullptr;
}

Uint8 clampByte(double v)
{
    if (v < 0.0) return 0;
    if (v > 255.0) return 255;
    return (Uint8)(v + 0.5);
}

SDL_Texture *ballSprite(SDL_Renderer *r, const Ball &ball, int diameter)
{
    if (!r || diameter < 5 || diameter > 128) return nullptr;
    if (gSpriteOwner != r) {
        resetBallSprites();
        gSpriteOwner = r;
    }
    int freeSlot = -1;
    int lruSlot = -1;
    for (int i = 0; i < SPRITE_CACHE; ++i) {
        BallSprite &s = gSprites[i];
        if (s.tex && s.num == ball.num && s.color == ball.color &&
            s.diameter == diameter) {
            s.stamp = ++gSpriteClock;
            return s.tex;
        }
        if (!s.tex) {
            if (freeSlot < 0) freeSlot = i;
        } else if (lruSlot < 0 || s.stamp < gSprites[lruSlot].stamp) {
            lruSlot = i;
        }
    }
    int slot = freeSlot >= 0 ? freeSlot : lruSlot;
    BallSprite &s = gSprites[slot];
    if (s.tex) {
        SDL_DestroyTexture(s.tex);
        s.tex = nullptr;
    }

    SDL_Surface *surf = SDL_CreateRGBSurfaceWithFormat(0, diameter, diameter, 32,
                                                       SDL_PIXELFORMAT_ARGB8888);
    if (!surf) return nullptr;
    Color base = rgb(ball.color);
    Color body = ball.stripe ? Color{238, 238, 232, 255} : base;
    const double rad = diameter * 0.5;
    const double cx = rad, cy = rad;
    const double lx = -0.42, ly = -0.55, lz = 0.72;
    const double ll = std::sqrt(lx * lx + ly * ly + lz * lz);
    const double Lx = lx / ll, Ly = ly / ll, Lz = lz / ll;
    double Hx = Lx, Hy = Ly, Hz = Lz + 1.0;
    const double hl = std::sqrt(Hx * Hx + Hy * Hy + Hz * Hz);
    Hx /= hl; Hy /= hl; Hz /= hl;

    SDL_LockSurface(surf);
    Uint32 *pixels = (Uint32 *)surf->pixels;
    int pitch = surf->pitch / (int)sizeof(Uint32);
    for (int y = 0; y < diameter; ++y) {
        for (int x = 0; x < diameter; ++x) {
            double cov = 0.0, rr = 0.0, gg = 0.0, bb = 0.0;
            for (int k = 0; k < 4; ++k) {
                double ox = (k & 1) ? 0.25 : -0.25;
                double oy = (k & 2) ? 0.25 : -0.25;
                double px = (x + 0.5 + ox) - cx;
                double py = (y + 0.5 + oy) - cy;
                double d2 = (px * px + py * py) / (rad * rad);
                if (d2 > 1.0) continue;
                cov += 1.0;
                double nz = std::sqrt(1.0 - d2);
                double nx = px / rad, ny = py / rad;
                double diff = nx * Lx + ny * Ly + nz * Lz;
                if (diff < 0.0) diff = 0.0;
                double spec = nx * Hx + ny * Hy + nz * Hz;
                if (spec < 0.0) spec = 0.0;
                /* spec^28 via repeated squaring: much cheaper than pow() and
                   this runs for every subsample while a sprite is baked. */
                double s2 = spec * spec;
                double s4 = s2 * s2;
                double s8 = s4 * s4;
                double s16 = s8 * s8;
                double s28 = s16 * s8 * s4;
                Color c = (ball.stripe && std::fabs(ny) < 0.46) ? base : body;
                double shadeK = 0.30 + 0.85 * diff;
                rr += c.r * shadeK + 235.0 * s28;
                gg += c.g * shadeK + 235.0 * s28;
                bb += c.b * shadeK + 235.0 * s28;
            }
            if (cov <= 0.0) {
                pixels[y * pitch + x] = 0;
                continue;
            }
            rr /= cov; gg /= cov; bb /= cov;
            Uint8 alpha = (Uint8)(cov * 0.25 * 255.0 + 0.5);
            pixels[y * pitch + x] = SDL_MapRGBA(surf->format, clampByte(rr),
                                                clampByte(gg), clampByte(bb), alpha);
        }
    }
    SDL_UnlockSurface(surf);

    SDL_Texture *tex = SDL_CreateTextureFromSurface(r, surf);
    SDL_FreeSurface(surf);
    if (!tex) return nullptr;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    s.num = ball.num;
    s.color = ball.color;
    s.diameter = diameter;
    s.tex = tex;
    s.stamp = ++gSpriteClock;
    return tex;
}

void drawUiText(SDL_Renderer *r, int x, int y, const char *text, int scale, Color c)
{
    int cx = x;
    for (const char *p = text; p && *p; ++p) {
        const UiGlyph *g = uiFontGlyph(*p);
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if (g->rows[row] & (1u << (4 - col))) {
                    fillRect(r, cx + col * scale, y + row * scale, scale, scale, c);
                }
            }
        }
        cx += 6 * scale;
    }
}

void drawUiTextCentered(SDL_Renderer *r, int cx, int y, const char *text,
                        int scale, Color c)
{
    int w = (int)std::strlen(text) * 6 * scale - scale;
    drawUiText(r, cx - w / 2, y, text, scale, c);
}

/* Number-only view: the balls themselves are hidden and each ball is replaced
   by its number at the ball position. The glyph size follows the projected
   radius, so near balls get big digits and the rack stays readable. */
void drawBallNumberLabel(SDL_Renderer *r, double cx, double cy,
                         double ballRadiusPx, int num)
{
    char text[4];
    if (num > 0) {
        int n = num % 100;
        if (n >= 10) {
            text[0] = (char)('0' + n / 10);
            text[1] = (char)('0' + n % 10);
            text[2] = '\0';
        } else {
            text[0] = (char)('0' + n);
            text[1] = '\0';
        }
    } else {
        text[0] = 'C';
        text[1] = '\0';
    }
    int scale = (int)(ballRadiusPx / 9.0);
    if (scale < 1) scale = 1;
    if (scale > 3) scale = 3;
    int h = 7 * scale;
    int x = (int)(cx + 0.5);
    int y = (int)(cy - h * 0.5 + 0.5);
    Color outline{6, 10, 14, 240};
    drawUiTextCentered(r, x - 1, y, text, scale, outline);
    drawUiTextCentered(r, x + 1, y, text, scale, outline);
    drawUiTextCentered(r, x, y - 1, text, scale, outline);
    drawUiTextCentered(r, x, y + 1, text, scale, outline);
    drawUiTextCentered(r, x, y, text, scale, Color{255, 248, 214, 255});
}

void drawBackground(SDL_Renderer *r)
{
    for (int y = 0; y < VIEW_H; ++y) {
        double t = (double)y / VIEW_H;
        Color c{(unsigned char)(10 + 12 * t),
                (unsigned char)(14 + 16 * t),
                (unsigned char)(26 + 18 * t), 255};
        line2(r, 0, y, VIEW_W, y, c);
    }
}

struct TablePalette {
    uint32_t side[4];
    uint32_t railTop;
    uint32_t railInner;
    uint32_t felt[2];
    uint32_t pocket;
    uint32_t cushionLine;
};

const TablePalette kTablePalettes[TABLE_TYPE_COUNT] = {
    {{0x4C2A1A, 0x3C2116, 0x341C12, 0x442517}, 0x643B24, 0x412414,
     {0x176A4A, 0x1A7452}, 0x2A160E, 0xA5CDB4},
    {{0x2E3540, 0x262C36, 0x20252D, 0x2A313B}, 0x3A4450, 0x232A33,
     {0x1B4C7A, 0x1E5688}, 0x16232E, 0xA8C4E0},
    {{0x2A1A10, 0x22150C, 0x1C110A, 0x251710}, 0x3A2418, 0x1A0F0A,
     {0x0F5A3A, 0x126040}, 0x120D08, 0x9FD0B8}
};

void drawTable(SDL_Renderer *r, const Game *g)
{
    const TablePalette &pal = kTablePalettes[g->tableType];
    const double halfL = g->tableLen * 0.5;
    const double halfW = g->tableWidth * 0.5;
    const double rail = 0.105;
    const double railZ = 0.075;
    const double bottomZ = -0.34;

    Point a = project2(-halfL - rail, -halfW - rail, railZ);
    Point b = project2( halfL + rail, -halfW - rail, railZ);
    Point c = project2( halfL + rail,  halfW + rail, railZ);
    Point d = project2(-halfL - rail,  halfW + rail, railZ);
    Point qa = project2(-halfL - rail, -halfW - rail, bottomZ);
    Point qb = project2( halfL + rail, -halfW - rail, bottomZ);
    Point qc = project2( halfL + rail,  halfW + rail, bottomZ);
    Point qd = project2(-halfL - rail,  halfW + rail, bottomZ);

    Point sa = project2(-halfL - rail - 0.12, -halfW - rail - 0.12, bottomZ - 0.02);
    Point sb = project2( halfL + rail + 0.12, -halfW - rail - 0.12, bottomZ - 0.02);
    Point sc = project2( halfL + rail + 0.12,  halfW + rail + 0.12, bottomZ - 0.02);
    Point sd = project2(-halfL - rail - 0.12,  halfW + rail + 0.12, bottomZ - 0.02);
    fillQuad(r, sa, sb, sc, sd, Color{5, 8, 13, 255});

    fillQuad(r, a, b, qb, qa, rgb(pal.side[0]));
    fillQuad(r, b, c, qc, qb, rgb(pal.side[1]));
    fillQuad(r, c, d, qd, qc, rgb(pal.side[2]));
    fillQuad(r, d, a, qa, qd, rgb(pal.side[3]));

    fillQuad(r, a, b, c, d, rgb(pal.railTop));

    Point ia = project2(-halfL - 0.025, -halfW - 0.025, 0.045);
    Point ib = project2( halfL + 0.025, -halfW - 0.025, 0.045);
    Point ic = project2( halfL + 0.025,  halfW + 0.025, 0.045);
    Point id = project2(-halfL - 0.025,  halfW + 0.025, 0.045);
    fillQuad(r, ia, ib, ic, id, rgb(pal.railInner));

    for (int band = 0; band < 8; ++band) {
        double x0 = -halfL + band * (g->tableLen / 8.0);
        double x1 = x0 + g->tableLen / 8.0;
        Point p0 = project2(x0, -halfW, 0.001);
        Point p1 = project2(x1, -halfW, 0.001);
        Point p2 = project2(x1,  halfW, 0.001);
        Point p3 = project2(x0,  halfW, 0.001);
        fillQuad(r, p0, p1, p2, p3,
                 (band & 1) ? rgb(pal.felt[0]) : rgb(pal.felt[1]));
    }

    /* Soft overhead light pool and a lit rail edge give the flat felt some
       depth without any per-pixel cost. */
    Point pool = project2(0.0, 0.0, 0.0015);
    if (pool.ok) {
        double pr = gFocal * (g->tableWidth * 0.62) / pool.depth;
        drawEllipse(r, pool.x, pool.y, pr, pr * 0.48,
                    Color{255, 255, 255, 12}, true);
    }
    line2(r, a.x, a.y, b.x, b.y, Color{255, 255, 255, 26}, 1);
    line2(r, d.x, d.y, c.x, c.y, Color{255, 255, 255, 18}, 1);

    Point h0 = project2(-halfL * 0.5, -halfW, 0.002);
    Point h1 = project2(-halfL * 0.5,  halfW, 0.002);
    line2(r, h0.x, h0.y, h1.x, h1.y, Color{(unsigned char)((pal.cushionLine >> 16) & 0xff), (unsigned char)((pal.cushionLine >> 8) & 0xff), (unsigned char)(pal.cushionLine & 0xff), 150}, 1);

    const double spots[3] = {-halfL * 0.5, 0.0, halfL * 0.5};
    for (int i = 0; i < 3; ++i) {
        Point s = project2(spots[i], 0.0, 0.003);
        double rr = gFocal * 0.006 / s.depth;
        drawEllipse(r, s.x, s.y, rr, rr * 0.6, Color{180, 210, 190, 170}, true);
    }

    for (int i = 0; i < POCKET_COUNT; ++i) {
        Vec2 pocket;
        gamePocketPos(g, i, &pocket);
        Point p = project2(pocket.x, pocket.y, 0.004);
        double rr = gFocal * g->pocketRadius / p.depth;
        drawEllipse(r, p.x, p.y, rr * 1.12, rr * 0.66, rgb(pal.pocket), true);
        drawEllipse(r, p.x, p.y, rr * 0.92, rr * 0.52, Color{6, 8, 10, 255}, true);
    }
}

struct BallDraw {
    int index;
    double depth;
};

void drawBalls(SDL_Renderer *r, const Game *g)
{
    BallDraw order[BALL_COUNT];
    int count = 0;
    for (int i = 0; i < BALL_COUNT; ++i) {
        if (g->balls[i].pocketed) continue;
        Vec3 center{g->balls[i].p.x, g->balls[i].p.y, BALL_RADIUS};
        Point p = project(center);
        if (!p.ok) continue;
        order[count].index = i;
        order[count].depth = p.depth;
        ++count;
    }
    std::sort(order, order + count, [](const BallDraw &a, const BallDraw &b) {
        return a.depth > b.depth;
    });

    for (int i = 0; i < count; ++i) {
        const Ball &ball = g->balls[order[i].index];
        Point floorP = project2(ball.p.x, ball.p.y, 0.0);
        Point center = project2(ball.p.x, ball.p.y, BALL_RADIUS * 1.05);
        if (!floorP.ok || !center.ok) continue;
        double rr = gFocal * BALL_RADIUS / center.depth * 1.34;
        if (rr < 2.0) rr = 2.0;

        if (g->numberView) {
            drawBallNumberLabel(r, center.x, center.y, rr, ball.num);
            continue;
        }

        /* Soft contact shadow: three nested ellipses fade the edge out. */
        drawEllipse(r, floorP.x, floorP.y + rr * 0.15,
                    rr * 1.12, rr * 0.46, Color{0, 0, 0, 45}, true);
        drawEllipse(r, floorP.x, floorP.y + rr * 0.15,
                    rr * 0.94, rr * 0.36, Color{0, 0, 0, 45}, true);
        drawEllipse(r, floorP.x, floorP.y + rr * 0.15,
                    rr * 0.70, rr * 0.25, Color{0, 0, 0, 45}, true);

        Color base = rgb(ball.color);
        Color body = ball.stripe ? Color{238, 238, 232, 255} : base;

        /* Baked, anti-aliased ball sprite; numbers are only drawn in the
           dedicated number view, so the colour identifies the ball. */
        int diameter = (int)std::lround(rr * 2.0);
        SDL_Texture *sprite = ballSprite(r, ball, diameter);
        if (sprite) {
            SDL_Rect dst{(int)std::lround(center.x - diameter * 0.5),
                         (int)std::lround(center.y - diameter * 0.5),
                         diameter, diameter};
            SDL_RenderCopy(r, sprite, NULL, &dst);
        } else {
            drawEllipse(r, center.x, center.y, rr, rr, body, true);
        }
    }
}

void drawDottedSegment(SDL_Renderer *r, Vec2 a, Vec2 b, Color c, double step)
{
    double dx = b.x - a.x;
    double dy = b.y - a.y;
    double len = std::sqrt(dx * dx + dy * dy);
    if (len < 1e-6) return;
    int dots = (int)(len / step);
    if (dots < 1) dots = 1;
    for (int i = 1; i <= dots; ++i) {
        double t = (double)i / dots;
        Vec3 p{a.x + dx * t, a.y + dy * t, BALL_RADIUS * 1.02};
        Point sp = project(p);
        if (!sp.ok) continue;
        double rad = gFocal * 0.004 / sp.depth;
        if (rad < 1.2) rad = 1.2;
        drawEllipse(r, sp.x, sp.y, rad, rad, c, true);
    }
}

/* Strike point offset in screen pixels, measured from the cue ball centre.
   Working in screen space keeps the marker and the cue aligned in both the 3D
   and the flat view. The offset length is clamped to the ball radius and then
   scaled by 0.66, so marker plus its dark ring always stay inside the rim. */
Vec2 cueTipScreenOffset(const Game *g, double ballRadiusPx)
{
    double x = g->cueOffsetX;
    double y = g->cueOffsetY;
    double len = std::sqrt(x * x + y * y);
    if (len > 1.0) {
        x /= len;
        y /= len;
    }
    return Vec2{x * ballRadiusPx * 0.66, y * ballRadiusPx * 0.66};
}

void drawCueAndGuide(SDL_Renderer *r, const Game *g)
{
    if (g->phase != PHASE_AIM) return;
    Vec2 cue = g->balls[0].p;
    double aim = g->aim + g->cueOffsetX * 0.05;
    Vec2 dir{std::cos(aim), std::sin(aim)};
    Point pcue = project2(cue.x, cue.y, BALL_RADIUS);
    double ballR = pcue.ok ? gFocal * BALL_RADIUS / pcue.depth : 8.0;
    Vec2 off = cueTipScreenOffset(g, ballR);

    if (g->guideOn) {
        Vec2 contact, ghost, targetDir;
        int targetNum = 0;
        bool ballHit = false;
        gameComputeAim(g, &contact, &ghost, &targetDir, &targetNum, &ballHit);
        drawDottedSegment(r, cue, contact, Color{225, 240, 255, 165}, 0.055);
        if (ballHit) {
            Point gp = project2(ghost.x, ghost.y, BALL_RADIUS);
            double rr = gFocal * BALL_RADIUS / gp.depth * 1.15;
            drawEllipse(r, gp.x, gp.y, rr, rr * 0.85,
                        Color{255, 255, 255, 170}, false);
            const int targetIndex = gameBallIndexByNumber(g, targetNum);
            if (targetIndex > 0) {
                Vec2 target = g->balls[targetIndex].p;
                Vec2 out{target.x + targetDir.x * 0.30,
                         target.y + targetDir.y * 0.30};
                drawDottedSegment(r, target, out, Color{255, 190, 90, 190}, 0.05);
            }
        }
    }

    double gap = 0.035 + g->power * 0.16;
    Vec2 tip{cue.x - dir.x * gap, cue.y - dir.y * gap};
    Vec2 butt{cue.x - dir.x * (gap + 0.62), cue.y - dir.y * (gap + 0.62)};
    Point ptip = project2(tip.x, tip.y, BALL_RADIUS * 1.05);
    Point pbutt = project2(butt.x, butt.y, BALL_RADIUS * 1.05);
    if (ptip.ok && pbutt.ok) {
        ptip.x += off.x;
        ptip.y += off.y;
        pbutt.x += off.x;
        pbutt.y += off.y;
        line2(r, pbutt.x, pbutt.y, ptip.x, ptip.y, rgb(0x8B5A2B), 5);
        line2(r, pbutt.x, pbutt.y, ptip.x, ptip.y, rgb(0xC89B5A), 2);
        Vec2 chalk{cue.x - dir.x * (gap + 0.07), cue.y - dir.y * (gap + 0.07)};
        Point pchalk = project2(chalk.x, chalk.y, BALL_RADIUS * 1.05);
        if (pchalk.ok) {
            pchalk.x += off.x;
            pchalk.y += off.y;
            line2(r, ptip.x, ptip.y, pchalk.x, pchalk.y, rgb(0x3A7BD5), 5);
        }
    }
}

void dimScreen(SDL_Renderer *r, unsigned char alpha)
{
    fillRect(r, 0, 0, VIEW_W, VIEW_H, Color{4, 7, 14, alpha});
}

void drawHud(SDL_Renderer *r, const Game *g)
{
    fillRect(r, 0, 0, VIEW_W, 34, Color{8, 12, 22, 230});
    drawUiText(r, 12, 10, "3D BILLIARDS", 2, rgb(0x5ADCE6));
    drawUiTextCentered(r, VIEW_W / 2, 10,
                       g->tutorial ? "TUTORIAL" : gameTurnLabel(g),
                       2, rgb(0xF2D75A));
    char remain[24];
    if (g->tutorial) {
        std::snprintf(remain, sizeof(remain), "%d/8", g->tutorialStep + 1);
    } else if (g->rules == RULES_9BALL) {
        std::snprintf(remain, sizeof(remain), "ON %d", gameLowestBall(g));
    } else if (g->rules == RULES_SNOOKER) {
        int on = gameSnookerOnValue(g);
        const char *name = on == 0 ? "RED" :
                           on < 0 ? "COLOUR" :
                           on == 2 ? "YELLOW" : on == 3 ? "GREEN" :
                           on == 4 ? "BROWN" : on == 5 ? "BLUE" :
                           on == 6 ? "PINK" : "BLACK";
        std::snprintf(remain, sizeof(remain), "ON %s", name);
    } else {
        std::snprintf(remain, sizeof(remain), "%d-%d",
                      gameGroupRemaining(g, 0), gameGroupRemaining(g, 1));
    }
    int remainW = (int)std::strlen(remain) * 12 - 2;
    drawUiText(r, VIEW_W - 12 - remainW, 10, remain, 2, rgb(0xD2E0F5));

    fillRect(r, 0, 428, VIEW_W, 52, Color{8, 12, 22, 230});
    drawUiTextCentered(r, VIEW_W / 2, 432,
                       g->tutorial
                           ? "A NEXT  B EXIT  START MENU"
                           : (g->focusView ? "RSTICK HIT  L1/R1 POWER  A SHOOT  START MENU"
                                           : "RSTICK AIM  L1/R1 POWER  A SHOOT  START MENU"),
                       2, rgb(0x9FB6D8));
    drawUiText(r, 12, 456, "POWER", 2, rgb(0x9FB6D8));
    fillRect(r, 84, 458, 220, 14, Color{30, 40, 60, 255});
    Color pc = g->power > 0.85 ? rgb(0xE85656) :
               (g->power > 0.55 ? rgb(0xF0B23C) : rgb(0x5AD9A0));
    fillRect(r, 86, 460, (int)(216 * g->power), 10, pc);
    char pct[16];
    std::snprintf(pct, sizeof(pct), "%d%%", (int)(g->power * 100.0));
    drawUiText(r, 316, 456, pct, 2, rgb(0xD2E0F5));
    drawUiText(r, 470, 456, g->focusView ? "R3 FOCUS ON" :
               (g->numberView ? "X NUMBERS ON" :
                (g->topView ? "Y/SEL TOP VIEW" : "Y/SEL 3D VIEW")),
               2, rgb(0x9FB6D8));

    if (g->phase == PHASE_ROLL && g->fastForward) {
        drawUiTextCentered(r, VIEW_W / 2, 42, "FAST >>", 3, rgb(0x5ADCE6));
    } else if (g->messageTime > 0.0 && g->phase != PHASE_MENU && g->phase != PHASE_OVER) {
        drawUiTextCentered(r, VIEW_W / 2, 42, g->message, 3, rgb(0xFFD75A));
    }
}

void drawMenu(SDL_Renderer *r, const Game *g)
{
    dimScreen(r, 200);
    drawUiTextCentered(r, VIEW_W / 2, 54, "3D BILLIARDS", 5, rgb(0x5ADCE6));
    drawUiTextCentered(r, VIEW_W / 2, 112, "R36S ARKOS EDITION", 2, rgb(0x8FA6C8));
    const char *options[3] = {"VS CPU", "2 PLAYERS", "TUTORIAL"};
    for (int i = 0; i < 3; ++i) {
        int y = 168 + i * 52;
        Color c = i == g->menuIndex ? rgb(0xFFD75A) : rgb(0xD2E0F5);
        if (i == g->menuIndex) {
            drawUiTextCentered(r, VIEW_W / 2 - 110, y, ">", 3, c);
        }
        drawUiTextCentered(r, VIEW_W / 2 + 16, y, options[i], 3, c);
    }

    drawUiTextCentered(r, VIEW_W / 2, 318, "TABLE  LR SWITCH", 2, rgb(0x8FA6C8));
    char table[48];
    std::snprintf(table, sizeof(table), "< %s >", gameTableName(g->tableType));
    drawUiTextCentered(r, VIEW_W / 2, 342, table, 3, rgb(0x5ADCE6));

    drawUiTextCentered(r, VIEW_W / 2, 392, "UD SELECT  A START", 2, rgb(0x8FA6C8));
    drawUiTextCentered(r, VIEW_W / 2, 416,
                       "Y/SEL VIEW  X NUMBERS  R3 FOCUS  B GUIDE  A SHOOT",
                       2, rgb(0x8FA6C8));
}

void drawPause(SDL_Renderer *r, const Game *g)
{
    dimScreen(r, 190);
    drawUiTextCentered(r, VIEW_W / 2, 150, "PAUSED", 5, rgb(0x5ADCE6));
    const char *items[2] = {"RESUME", "QUIT GAME"};
    for (int i = 0; i < 2; ++i) {
        bool sel = (g->pauseIndex == i);
        Color c = sel ? rgb(0xFFD75A) : rgb(0xD2E0F5);
        if (sel) drawUiTextCentered(r, VIEW_W / 2 - 72, 240 + i * 54, ">", 3, c);
        drawUiTextCentered(r, VIEW_W / 2 + 12, 240 + i * 54, items[i], 3, c);
    }
    drawUiTextCentered(r, VIEW_W / 2, 402, "UD SELECT  A CONFIRM  START RESUME",
                       2, rgb(0x8FA6C8));
}

void drawGameOver(SDL_Renderer *r, const Game *g)
{
    dimScreen(r, 200);
    drawUiTextCentered(r, VIEW_W / 2, 130, "GAME OVER", 5, rgb(0xFFD75A));
    if (g->message[0]) {
        drawUiTextCentered(r, VIEW_W / 2, 230, g->message, 3, rgb(0xD2E0F5));
    }
    drawUiTextCentered(r, VIEW_W / 2, 318, "A PLAY AGAIN  B MENU", 2, rgb(0x8FA6C8));
}

const int FLAT_RAIL = 28;
const int FLAT_FELT_W = 568;
const int FLAT_FELT_H = 312;
const int FLAT_FELT_X = 36;
const int FLAT_FELT_Y = 84;

double flatScaleX() { return (double)FLAT_FELT_W / gTableLen; }
double flatScaleY() { return (double)FLAT_FELT_H / gTableWidth; }
double gFlatZoom = 1.0;
Vec2 gFlatCenter{0.0, 0.0};

void flatPointRaw(Vec2 p, double *sx, double *sy)
{
    /* +y is the far side of the table in the 3D camera (eye at -y), so the
       flat map flips y as well; otherwise switching views mirrors the table. */
    *sx = FLAT_FELT_X + (p.x + gTableLen * 0.5) * flatScaleX();
    *sy = FLAT_FELT_Y + (gTableWidth * 0.5 - p.y) * flatScaleY();
}

void flatPoint(Vec2 p, double *sx, double *sy)
{
    double bx, by, cx, cy;
    flatPointRaw(p, &bx, &by);
    flatPointRaw(gFlatCenter, &cx, &cy);
    *sx = cx + (bx - cx) * gFlatZoom;
    *sy = cy + (by - cy) * gFlatZoom;
}

double flatBallRadius()
{
    return BALL_RADIUS * 0.5 * (flatScaleX() + flatScaleY()) * 1.34 * gFlatZoom;
}

void drawFlatTable(SDL_Renderer *r, const Game *g)
{
    const TablePalette &pal = kTablePalettes[g->tableType];
    double fx0, fy0, fx1, fy1;
    flatPoint(Vec2{-g->tableLen * 0.5, -g->tableWidth * 0.5}, &fx0, &fy0);
    flatPoint(Vec2{g->tableLen * 0.5, g->tableWidth * 0.5}, &fx1, &fy1);
    int x0 = (int)std::lround(fx0);
    int y0 = (int)std::lround(fy0);
    int x1 = (int)std::lround(fx1);
    int y1 = (int)std::lround(fy1);
    if (x0 > x1) { int t = x0; x0 = x1; x1 = t; }
    if (y0 > y1) { int t = y0; y0 = y1; y1 = t; }
    int w = x1 - x0;
    int h = y1 - y0;
    int rail = (int)std::lround(FLAT_RAIL * gFlatZoom);
    if (rail < 3) rail = 3;
    int border = (int)std::lround(6.0 * gFlatZoom);
    if (border < 2) border = 2;

    fillRect(r, x0 - rail - 3, y0 - rail + 5,
             w + 2 * rail + 6, h + 2 * rail + 3, Color{4, 7, 11, 255});
    fillRect(r, x0 - rail, y0 - rail, w + 2 * rail, h + 2 * rail, rgb(pal.railTop));
    fillRect(r, x0 - border, y0 - border,
             w + 2 * border, h + 2 * border, rgb(pal.railInner));

    for (int band = 0; band < 8; ++band) {
        int bx = x0 + band * w / 8;
        int bw = (band == 7) ? (x1 - bx) : (w / 8);
        fillRect(r, bx, y0, bw, h,
                 (band & 1) ? rgb(pal.felt[0]) : rgb(pal.felt[1]));
    }

    /* Gentle center light and edge falloff so the felt is not a flat block. */
    drawEllipse(r, (x0 + x1) * 0.5, (y0 + y1) * 0.5,
                w * 0.42, h * 0.40, Color{255, 255, 255, 12}, true);
    for (int i = 0; i < 8; ++i) {
        Uint8 alpha = (Uint8)(26 - i * 3);
        fillRect(r, x0, y0 + i, w, 1, Color{0, 0, 0, alpha});
        fillRect(r, x0, y1 - i, w, 1, Color{0, 0, 0, alpha});
    }

    int headX = x0 + w / 4;
    line2(r, headX, y0, headX, y1,
          Color{(unsigned char)((pal.cushionLine >> 16) & 0xff), (unsigned char)((pal.cushionLine >> 8) & 0xff), (unsigned char)(pal.cushionLine & 0xff), 150}, 1);
    const double spots[3] = {0.25, 0.5, 0.75};
    for (int i = 0; i < 3; ++i) {
        double sx = x0 + spots[i] * w;
        double sy = y0 + h * 0.5;
        drawEllipse(r, sx, sy, 2.5, 2.5, Color{180, 210, 190, 170}, true);
    }

    for (int i = 0; i < POCKET_COUNT; ++i) {
        Vec2 pocket;
        gamePocketPos(g, i, &pocket);
        double sx, sy;
        flatPoint(pocket, &sx, &sy);
        double pr = g->pocketRadius * 0.5 * (flatScaleX() + flatScaleY()) * gFlatZoom;
        drawEllipse(r, sx, sy, pr * 1.15, pr * 1.15, rgb(pal.pocket), true);
        drawEllipse(r, sx, sy, pr, pr, Color{6, 8, 10, 255}, true);
    }
}

void drawFlatBalls(SDL_Renderer *r, const Game *g)
{
    struct FlatBall { int index; double y; };
    FlatBall order[BALL_COUNT];
    int count = 0;
    for (int i = 0; i < BALL_COUNT; ++i) {
        if (g->balls[i].pocketed) continue;
        order[count].index = i;
        order[count].y = g->balls[i].p.y;
        ++count;
    }
    std::sort(order, order + count, [](const FlatBall &a, const FlatBall &b) {
        return a.y < b.y;
    });

    for (int i = 0; i < count; ++i) {
        const Ball &ball = g->balls[order[i].index];
        double cx, cy;
        flatPoint(ball.p, &cx, &cy);
        double rr = flatBallRadius();

        if (g->numberView) {
            drawBallNumberLabel(r, cx, cy, rr, ball.num);
            continue;
        }

        drawEllipse(r, cx + 2, cy + 3, rr * 1.12, rr * 0.92,
                    Color{0, 0, 0, 40}, true);
        drawEllipse(r, cx + 1, cy + 2, rr * 0.94, rr * 0.78,
                    Color{0, 0, 0, 40}, true);

        Color base = rgb(ball.color);
        Color body = ball.stripe ? Color{238, 238, 232, 255} : base;
        int diameter = (int)std::lround(rr * 2.0);
        SDL_Texture *sprite = ballSprite(r, ball, diameter);
        if (sprite) {
            SDL_Rect dst{(int)std::lround(cx - diameter * 0.5),
                         (int)std::lround(cy - diameter * 0.5),
                         diameter, diameter};
            SDL_RenderCopy(r, sprite, NULL, &dst);
        } else {
            drawEllipse(r, cx, cy, rr, rr, body, true);
        }
    }
}

void flatDots(SDL_Renderer *r, Vec2 a, Vec2 b, Color c)
{
    for (int i = 1; i <= 12; ++i) {
        double t = (double)i / 12.0;
        Vec2 p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
        double sx, sy;
        flatPoint(p, &sx, &sy);
        drawEllipse(r, sx, sy, 2.0, 2.0, c, true);
    }
}

void drawFlatCueAndGuide(SDL_Renderer *r, const Game *g)
{
    if (g->phase != PHASE_AIM) return;
    Vec2 cue = g->balls[0].p;
    double aim = g->aim + g->cueOffsetX * 0.05;
    Vec2 dir{std::cos(aim), std::sin(aim)};
    Vec2 off = cueTipScreenOffset(g, flatBallRadius());

    if (g->guideOn) {
        Vec2 contact, ghost, targetDir;
        int targetNum = 0;
        bool ballHit = false;
        gameComputeAim(g, &contact, &ghost, &targetDir, &targetNum, &ballHit);
        flatDots(r, cue, contact, Color{225, 240, 255, 190});
        if (ballHit) {
            double gx, gy;
            flatPoint(ghost, &gx, &gy);
            double rr = flatBallRadius() * 0.95;
            drawEllipse(r, gx, gy, rr, rr, Color{255, 255, 255, 190}, false);
            const int targetIndex = gameBallIndexByNumber(g, targetNum);
            if (targetIndex > 0) {
                Vec2 target = g->balls[targetIndex].p;
                Vec2 out{target.x + targetDir.x * 0.30,
                         target.y + targetDir.y * 0.30};
                flatDots(r, target, out, Color{255, 190, 90, 210});
            }
        }
    }

    double gap = 0.035 + g->power * 0.16;
    Vec2 tip{cue.x - dir.x * gap, cue.y - dir.y * gap};
    Vec2 butt{cue.x - dir.x * (gap + 0.62), cue.y - dir.y * (gap + 0.62)};
    double tx, ty, bx, by;
    flatPoint(tip, &tx, &ty);
    flatPoint(butt, &bx, &by);
    tx += off.x;
    ty += off.y;
    bx += off.x;
    by += off.y;
    line2(r, bx, by, tx, ty, rgb(0x8B5A2B), 6);
    line2(r, bx, by, tx, ty, rgb(0xC89B5A), 2);
    Vec2 chalk{cue.x - dir.x * (gap + 0.07), cue.y - dir.y * (gap + 0.07)};
    double cx, cy;
    flatPoint(chalk, &cx, &cy);
    cx += off.x;
    cy += off.y;
    line2(r, tx, ty, cx, cy, rgb(0x3A7BD5), 6);
}

void drawFocusReticle(SDL_Renderer *r, const Game *g)
{
    Vec2 cue = g->balls[0].p;
    double sx = 0.0, sy = 0.0;
    if (g->topView) {
        flatPoint(cue, &sx, &sy);
    } else {
        Point p = project2(cue.x, cue.y, BALL_RADIUS * 1.05);
        if (!p.ok) return;
        sx = p.x;
        sy = p.y;
    }
    double ballR = flatBallRadius();
    if (!g->topView) {
        Point pc = project2(cue.x, cue.y, BALL_RADIUS);
        if (pc.ok) ballR = gFocal * BALL_RADIUS / pc.depth;
    }
    if (ballR < 8.0) ballR = 8.0;

    /* Ball rim: makes the strike surface boundary explicit so the player can
       see the marker is constrained to the cue ball face. */
    drawEllipse(r, sx, sy, ballR, ballR, Color{150, 236, 255, 130}, false);

    Color cross{26, 76, 96, 235};
    double arm0 = ballR * 0.30;
    double arm1 = ballR * 0.50;
    if (arm0 < 5.0) arm0 = 5.0;
    if (arm1 < arm0 + 7.0) arm1 = arm0 + 7.0;
    line2(r, sx - arm1, sy, sx - arm0, sy, cross);
    line2(r, sx + arm0, sy, sx + arm1, sy, cross);
    line2(r, sx, sy - arm1, sx, sy - arm0, cross);
    line2(r, sx, sy + arm0, sx, sy + arm1, cross);

    /* Strike point marker: dark ring behind a bright disc so it reads at this
       small screen size against both the white cue ball and the felt. */
    double mr = ballR * 0.17;
    if (mr < 4.0) mr = 4.0;
    double maxOff = ballR - (mr + 2.0) - 1.0;
    if (maxOff < 0.0) maxOff = 0.0;
    Vec2 off = cueTipScreenOffset(g, ballR);
    double offLen = std::sqrt(off.x * off.x + off.y * off.y);
    if (offLen > maxOff && offLen > 1e-6) {
        off.x *= maxOff / offLen;
        off.y *= maxOff / offLen;
    }
    double cx = sx + off.x;
    double cy = sy + off.y;
    line2(r, sx, sy, cx, cy, Color{255, 226, 120, 150}, 1);
    drawEllipse(r, cx, cy, mr + 2.0, mr + 2.0, Color{6, 10, 14, 255}, true);
    drawEllipse(r, cx, cy, mr, mr, Color{255, 210, 60, 255}, true);
}

void drawCueStroke(SDL_Renderer *r, const Game *g)
{
    if (g->strikeTime <= 0.0) return;
    double t = 1.0 - g->strikeTime / 0.14;
    if (t < 0.0) t = 0.0;
    if (t > 1.0) t = 1.0;
    Vec2 dir{std::cos(g->strikeAim), std::sin(g->strikeAim)};
    double gap = 0.035 + g->strikePower * 0.16;
    double remain = gap * (1.0 - t);
    Vec2 tip{g->strikeCue.x - dir.x * remain, g->strikeCue.y - dir.y * remain};
    Vec2 butt{g->strikeCue.x - dir.x * (remain + 0.62),
              g->strikeCue.y - dir.y * (remain + 0.62)};
    Vec2 chalk{g->strikeCue.x - dir.x * (remain + 0.07),
               g->strikeCue.y - dir.y * (remain + 0.07)};

    if (g->topView) {
        double tx, ty, bx, by, cx, cy;
        flatPoint(tip, &tx, &ty);
        flatPoint(butt, &bx, &by);
        flatPoint(chalk, &cx, &cy);
        line2(r, bx, by, tx, ty, rgb(0x8B5A2B), 6);
        line2(r, bx, by, tx, ty, rgb(0xC89B5A), 2);
        line2(r, tx, ty, cx, cy, rgb(0x3A7BD5), 6);
    } else {
        Point ptip = project2(tip.x, tip.y, BALL_RADIUS * 1.05);
        Point pbutt = project2(butt.x, butt.y, BALL_RADIUS * 1.05);
        Point pchalk = project2(chalk.x, chalk.y, BALL_RADIUS * 1.05);
        if (!ptip.ok || !pbutt.ok || !pchalk.ok) return;
        line2(r, pbutt.x, pbutt.y, ptip.x, ptip.y, rgb(0x8B5A2B), 5);
        line2(r, pbutt.x, pbutt.y, ptip.x, ptip.y, rgb(0xC89B5A), 2);
        line2(r, ptip.x, ptip.y, pchalk.x, pchalk.y, rgb(0x3A7BD5), 5);
    }
}

} // namespace

void renderFrame(SDL_Renderer *renderer, const Game *game)
{
    if (!renderer || !game) return;
    gTableLen = game->tableLen;
    gTableWidth = game->tableWidth;
    gPocketRadius = game->pocketRadius;
    setupCamera(game);
    gFlatCenter = game->balls[0].p;
    /* Flat view keeps a fixed full-table camera: table, pockets and balls share
       the same transform so stick/focus zoom cannot push balls off the table.
       Focus only applies a gentle zoom so the rack stays visible. */
    gFlatZoom = game->focusView ? 1.3 : 1.0;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, 10, 14, 26, 255);
    SDL_RenderClear(renderer);

    drawBackground(renderer);
    if (game->topView) {
        drawFlatTable(renderer, game);
        drawFlatBalls(renderer, game);
    } else {
        drawTable(renderer, game);
        drawBalls(renderer, game);
    }

    if (game->phase == PHASE_MENU) {
        drawMenu(renderer, game);
        SDL_RenderPresent(renderer);
        return;
    }

    if (game->topView) drawFlatCueAndGuide(renderer, game);
    else drawCueAndGuide(renderer, game);
    if (game->phase == PHASE_ROLL) drawCueStroke(renderer, game);
    if (game->focusView) drawFocusReticle(renderer, game);
    drawHud(renderer, game);
    if (game->paused) drawPause(renderer, game);
    if (game->phase == PHASE_OVER) drawGameOver(renderer, game);
    SDL_RenderPresent(renderer);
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
