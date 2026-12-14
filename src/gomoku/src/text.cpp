#include "text.h"

#include "cjk_font.h"
#include "font.h"

#include <SDL.h>

#include <map>
#include <vector>

namespace {

SDL_Renderer *gRenderer = NULL;
std::map<unsigned long long, SDL_Texture *> gCache;

int asciiScale(int size)
{
    if (size >= 44) return 5;
    if (size >= 30) return 4;
    if (size >= 22) return 3;
    return 2;
}

int advanceFor(unsigned cp, int size)
{
    if (cp < 128) return 6 * asciiScale(size);
    return size + size / 8;
}

const unsigned char *findCjkGlyph(unsigned cp)
{
    for (int i = 0; i < CJK_GLYPH_COUNT; ++i) {
        if (kCjkGlyphs[i].codepoint == cp) return kCjkGlyphs[i].pixels;
    }
    return NULL;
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

/* Area-average the 32x32 glyph into the requested pixel box. */
int sampleGlyph(const unsigned char *pixels, int dx, int dy, int size)
{
    int x0 = dx * CJK_GLYPH_SIZE / size;
    int y0 = dy * CJK_GLYPH_SIZE / size;
    int x1 = (dx + 1) * CJK_GLYPH_SIZE / size;
    int y1 = (dy + 1) * CJK_GLYPH_SIZE / size;
    if (x1 <= x0) x1 = x0 + 1;
    if (y1 <= y0) y1 = y0 + 1;
    if (x1 > CJK_GLYPH_SIZE) x1 = CJK_GLYPH_SIZE;
    if (y1 > CJK_GLYPH_SIZE) y1 = CJK_GLYPH_SIZE;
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

SDL_Texture *cjkTexture(unsigned cp, int size, TextColor color)
{
    if (!gRenderer) return NULL;
    unsigned long long key = ((unsigned long long)cp << 40) |
                             ((unsigned long long)size << 24) |
                             ((unsigned long long)color.r << 16) |
                             ((unsigned long long)color.g << 8) |
                             (unsigned long long)color.b;
    std::map<unsigned long long, SDL_Texture *>::iterator it = gCache.find(key);
    if (it != gCache.end()) return it->second;

    const unsigned char *src = findCjkGlyph(cp);
    if (!src) return NULL;

    SDL_Texture *tex = SDL_CreateTexture(gRenderer, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STATIC, size, size);
    if (!tex) return NULL;

    std::vector<Uint32> pixels((size_t)size * size, 0);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            int alpha = sampleGlyph(src, x, y, size);
            if (alpha <= 0) continue;
            pixels[(size_t)y * size + x] = ((Uint32)alpha << 24) |
                                           ((Uint32)color.r << 16) |
                                           ((Uint32)color.g << 8) |
                                           (Uint32)color.b;
        }
    }
    SDL_UpdateTexture(tex, NULL, pixels.data(), size * (int)sizeof(Uint32));
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    gCache[key] = tex;
    return tex;
}

void drawAscii(SDL_Renderer *renderer, int x, int y, unsigned cp, int size,
               TextColor color)
{
    const UiGlyph *glyph = uiFontGlyph((char)cp);
    if (!glyph) return;
    int scale = asciiScale(size);
    int top = y + (size - 7 * scale) / 2;
    if (top < y) top = y;
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
    for (int row = 0; row < 7; ++row) {
        unsigned bits = glyph->rows[row];
        int col = 0;
        while (col < 5) {
            if (!(bits & (0x10u >> col))) { ++col; continue; }
            int start = col;
            while (col < 5 && (bits & (0x10u >> col))) ++col;
            SDL_Rect r;
            r.x = x + start * scale;
            r.y = top + row * scale;
            r.w = (col - start) * scale;
            r.h = scale;
            SDL_RenderFillRect(renderer, &r);
        }
    }
}

} // namespace

TextColor textColor(unsigned char r, unsigned char g, unsigned char b)
{
    TextColor c;
    c.r = r;
    c.g = g;
    c.b = b;
    return c;
}

void textInit(SDL_Renderer *renderer)
{
    if (renderer != gRenderer) {
        textShutdown();
        gRenderer = renderer;
    }
}

void textShutdown(void)
{
    for (std::map<unsigned long long, SDL_Texture *>::iterator it = gCache.begin();
         it != gCache.end(); ++it) {
        if (it->second) SDL_DestroyTexture(it->second);
    }
    gCache.clear();
}

int textWidth(const char *utf8, int size)
{
    if (!utf8) return 0;
    int width = 0;
    for (const unsigned char *p = (const unsigned char *)utf8; *p;) {
        int used = 1;
        unsigned cp = decodeUtf8(p, &used);
        width += advanceFor(cp, size);
        p += used;
    }
    return width > 0 ? width - size / 16 : 0;
}

void textDraw(SDL_Renderer *renderer, int x, int y, const char *utf8, int size,
              TextColor color)
{
    if (!utf8 || size <= 0) return;
    if (!renderer) renderer = gRenderer;
    if (!renderer) return;

    int pen = x;
    for (const unsigned char *p = (const unsigned char *)utf8; *p;) {
        int used = 1;
        unsigned cp = decodeUtf8(p, &used);
        if (cp < 128) {
            drawAscii(renderer, pen, y, cp, size, color);
            pen += 6 * asciiScale(size);
        } else {
            SDL_Texture *tex = cjkTexture(cp, size, color);
            if (tex) {
                SDL_Rect dst;
                dst.x = pen;
                dst.y = y;
                dst.w = size;
                dst.h = size;
                SDL_RenderCopy(renderer, tex, NULL, &dst);
            }
            pen += size + size / 8;
        }
        p += used;
    }
}

void textDrawCenter(SDL_Renderer *renderer, int cx, int y, const char *utf8,
                    int size, TextColor color)
{
    textDraw(renderer, cx - textWidth(utf8, size) / 2, y, utf8, size, color);
}

void textDrawRight(SDL_Renderer *renderer, int right, int y, const char *utf8,
                   int size, TextColor color)
{
    textDraw(renderer, right - textWidth(utf8, size), y, utf8, size, color);
}
