#ifndef R36S_GOMOKU_RENDERER_H
#define R36S_GOMOKU_RENDERER_H

struct SDL_Renderer;
struct Game;

#define VIEW_W 640
#define VIEW_H 480

void renderFrame(SDL_Renderer *renderer, const Game *game);
bool renderSaveBmp(SDL_Renderer *renderer, const char *path);

#endif
