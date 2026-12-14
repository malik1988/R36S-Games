#ifndef RENDER_H
#define RENDER_H

struct SDL_Renderer;

#define VIEW_W 640
#define VIEW_H 480

typedef enum {
    SCREEN_MENU = 0,
    SCREEN_PLAY,
    SCREEN_PAUSE,
    SCREEN_OVER
} Screen;

void renderFrame(struct SDL_Renderer *r, const struct Tetris *g, Screen screen, int menuIndex);
int renderSaveBmp(struct SDL_Renderer *r, const char *path);

#endif
