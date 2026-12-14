#ifndef R36S_GOMOKU_TEXT_H
#define R36S_GOMOKU_TEXT_H

struct SDL_Renderer;

struct TextColor {
    unsigned char r, g, b;
};

TextColor textColor(unsigned char r, unsigned char g, unsigned char b);

void textInit(SDL_Renderer *renderer);
void textShutdown(void);

/* Width in pixels of the UTF-8 string at the given glyph height. */
int textWidth(const char *utf8, int size);

/* Chinese glyphs are drawn `size` pixels tall; ASCII uses the 5x7 bitmap font
   scaled to match. (x, y) is the top-left corner of the text box. */
void textDraw(SDL_Renderer *renderer, int x, int y, const char *utf8, int size,
              TextColor color);
void textDrawCenter(SDL_Renderer *renderer, int cx, int y, const char *utf8,
                    int size, TextColor color);
void textDrawRight(SDL_Renderer *renderer, int right, int y, const char *utf8,
                   int size, TextColor color);

#endif
