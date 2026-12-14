#ifndef POKER_UI_H
#define POKER_UI_H

struct SDL_Renderer;
struct Ddz;
struct Sj;

#define VIEW_W 640
#define VIEW_H 480

void renderMenu(SDL_Renderer *r, int menuIndex);
void renderDdz(SDL_Renderer *r, const Ddz *d);
void renderSj(SDL_Renderer *r, const Sj *s);
void renderRules(SDL_Renderer *r, int page);
void renderPause(SDL_Renderer *r, const char *title, int pauseIndex);

bool uiSaveBmp(SDL_Renderer *r, const char *path);

#endif
