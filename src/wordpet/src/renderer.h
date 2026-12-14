#ifndef R36S_WORDPET_RENDERER_H
#define R36S_WORDPET_RENDERER_H

struct SDL_Renderer;
struct Game;
struct WordBank;

struct BankChoice {
    const char *name;
    int count;
    const WordBank *bank;
};

#define VIEW_W 640
#define VIEW_H 480

void renderFrame(SDL_Renderer *renderer, const Game *game, const WordBank *bank,
                 const BankChoice *choices, int choiceCount);

#endif
