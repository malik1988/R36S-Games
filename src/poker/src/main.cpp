#include "audio.h"
#include "cards.h"
#include "combo.h"
#include "ddz.h"
#include "scale.h"
#include "sj.h"
#include "text.h"
#include "ui.h"

#include <SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

enum {
    SCR_MENU = 0,
    SCR_DDZ = 1,
    SCR_SJ = 2,
    SCR_RULES = 3
};

struct Repeat {
    int dir;
    int acc;
    int repeating;
};

struct App {
    int screen;
    int menuIndex;
    int rulesPage;
    int rulesReturn;
    int paused;
    int pauseIndex;
    int running;
    Ddz ddz;
    Sj sj;
    SDL_GameController *pad;
    unsigned seed;
    Repeat move;
};


int gTotal = 0;
int gPass = 0;

void check(const char *name, bool condition)
{
    ++gTotal;
    if (condition) {
        ++gPass;
    } else {
        std::fprintf(stderr, "FAIL: %s\n", name);
    }
}

int feedRepeat(Repeat *rep, int dir, int dtMs)
{
    if (dir != rep->dir) {
        rep->dir = dir;
        rep->acc = 0;
        rep->repeating = 0;
        return dir >= 0 ? 1 : 0;
    }
    if (dir < 0) return 0;
    rep->acc += dtMs;
    int steps = 0;
    if (!rep->repeating) {
        if (rep->acc >= 170) {
            rep->acc -= 170;
            rep->repeating = 1;
            ++steps;
        }
    }
    if (rep->repeating) {
        while (rep->acc >= 55) {
            rep->acc -= 55;
            ++steps;
        }
    }
    return steps;
}

int readDirection(const App *app)
{
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    bool up = keys[SDL_SCANCODE_UP] || keys[SDL_SCANCODE_W];
    bool down = keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_S];
    bool left = keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_A];
    bool right = keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_D];

    if (app->pad) {
        if (SDL_GameControllerGetButton(app->pad, SDL_CONTROLLER_BUTTON_DPAD_UP)) up = true;
        if (SDL_GameControllerGetButton(app->pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) down = true;
        if (SDL_GameControllerGetButton(app->pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) left = true;
        if (SDL_GameControllerGetButton(app->pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) right = true;
        const int deadzone = 16000;
        int ax = SDL_GameControllerGetAxis(app->pad, SDL_CONTROLLER_AXIS_LEFTX);
        int ay = SDL_GameControllerGetAxis(app->pad, SDL_CONTROLLER_AXIS_LEFTY);
        if (std::abs(ax) > deadzone || std::abs(ay) > deadzone) {
            if (std::abs(ay) >= std::abs(ax)) {
                if (ay < 0) up = true;
                else down = true;
            } else {
                if (ax < 0) left = true;
                else right = true;
            }
        }
    }

    if (up) return 0;
    if (right) return 1;
    if (down) return 2;
    if (left) return 3;
    return -1;
}

void startDdz(App *app)
{
    unsigned seed = app->seed ? app->seed : (unsigned)SDL_GetTicks();
    ddzNewMatch(&app->ddz, seed);
    app->screen = SCR_DDZ;
    app->paused = 0;
}

void startSj(App *app)
{
    unsigned seed = app->seed ? app->seed : (unsigned)SDL_GetTicks();
    sjNewMatch(&app->sj, seed);
    app->screen = SCR_SJ;
    app->paused = 0;
}

void openRules(App *app)
{
    app->rulesReturn = app->screen;
    app->rulesPage = app->screen == SCR_SJ ? 1 : 0;
    app->screen = SCR_RULES;
}

void confirmPause(App *app)
{
    switch (app->pauseIndex) {
    case 0:
        app->paused = 0;
        break;
    case 1:
        if (app->screen == SCR_DDZ) ddzNewRound(&app->ddz);
        else if (app->screen == SCR_SJ) sjNewRound(&app->sj);
        app->paused = 0;
        break;
    case 2:
        app->screen = SCR_MENU;
        app->paused = 0;
        break;
    default:
        app->running = 0;
        break;
    }
}

void actionConfirm(App *app)
{
    if (app->paused) {
        confirmPause(app);
        return;
    }
    switch (app->screen) {
    case SCR_MENU:
        if (app->menuIndex == 0) startDdz(app);
        else if (app->menuIndex == 1) startSj(app);
        else openRules(app);
        break;
    case SCR_RULES:
        app->screen = app->rulesReturn;
        break;
    case SCR_DDZ:
        if (app->ddz.phase == DDZ_BID && app->ddz.bidTurn == 0) {
            ddzHumanConfirmBid(&app->ddz);
        } else if (app->ddz.phase == DDZ_PLAY && app->ddz.turn == 0) {
            ddzToggleCard(&app->ddz);
        } else if (app->ddz.phase == DDZ_OVER) {
            ddzNewRound(&app->ddz);
        }
        break;
    case SCR_SJ:
        if (app->sj.phase == SJ_DECLARE && app->sj.declCurrentSeat == 0) {
            sjHumanDeclare(&app->sj);
        } else if (app->sj.phase == SJ_BURY && app->sj.dealerSeat == 0) {
            sjBuryToggle(&app->sj);
        } else if (app->sj.phase == SJ_PLAY && app->sj.turn == 0) {
            sjPlayHumanCard(&app->sj);
        } else if (app->sj.phase == SJ_OVER) {
            if (app->sj.matchOver) startSj(app);
            else sjNewRound(&app->sj);
        }
        break;
    default:
        break;
    }
}

void actionPlay(App *app)
{
    if (app->paused) return;
    if (app->screen == SCR_DDZ) {
        if (app->ddz.phase == DDZ_PLAY && app->ddz.turn == 0)
            ddzPlaySelected(&app->ddz);
    } else if (app->screen == SCR_SJ) {
        if (app->sj.phase == SJ_BURY && app->sj.dealerSeat == 0)
            sjBuryConfirm(&app->sj);
        else if (app->sj.phase == SJ_PLAY && app->sj.turn == 0)
            sjPlayHumanCard(&app->sj);
    }
}

void actionBack(App *app)
{
    if (app->paused) {
        app->paused = 0;
        return;
    }
    switch (app->screen) {
    case SCR_MENU:
        app->running = 0;
        break;
    case SCR_RULES:
        app->screen = app->rulesReturn;
        break;
    case SCR_DDZ:
        if (app->ddz.phase == DDZ_BID && app->ddz.bidTurn == 0) {
            ddzBid(&app->ddz, 0, 0);
        } else if (app->ddz.phase == DDZ_PLAY && app->ddz.turn == 0) {
            if (app->ddz.selectedCount > 0) ddzClearSelection(&app->ddz);
            else ddzPass(&app->ddz);
        } else if (app->ddz.phase == DDZ_OVER) {
            app->screen = SCR_MENU;
        }
        break;
    case SCR_SJ:
        if (app->sj.phase == SJ_DECLARE && app->sj.declCurrentSeat == 0) {
            app->sj.declCursor = app->sj.declOptionCount > 0
                                     ? app->sj.declOptionCount - 1
                                     : 0;
            sjHumanDeclare(&app->sj);
        } else if (app->sj.phase == SJ_BURY && app->sj.dealerSeat == 0) {
            sjBuryClear(&app->sj);
        } else if (app->sj.phase == SJ_OVER) {
            app->screen = SCR_MENU;
        }
        break;
    default:
        break;
    }
}

void actionHint(App *app)
{
    if (app->paused) return;
    if (app->screen == SCR_DDZ && app->ddz.phase == DDZ_PLAY)
        ddzHint(&app->ddz);
    else if (app->screen == SCR_SJ && app->sj.phase == SJ_PLAY)
        sjHint(&app->sj);
}

void actionStart(App *app)
{
    if (app->screen == SCR_MENU) {
        app->running = 0;
        return;
    }
    if (app->screen == SCR_RULES) {
        app->screen = app->rulesReturn;
        return;
    }
    if (app->paused) {
        app->paused = 0;
        return;
    }
    if (app->screen == SCR_DDZ || app->screen == SCR_SJ) {
        bool over = app->screen == SCR_DDZ ? app->ddz.phase == DDZ_OVER
                                          : app->sj.phase == SJ_OVER;
        if (over) return;
        app->paused = 1;
        app->pauseIndex = 0;
    }
}

void actionRules(App *app)
{
    if (app->screen == SCR_RULES) {
        app->screen = app->rulesReturn;
        return;
    }
    if (!app->paused) openRules(app);
}

void actionJump(App *app, int delta)
{
    if (app->paused) return;
    if (app->screen == SCR_DDZ) {
        if (app->ddz.phase == DDZ_PLAY) ddzJumpCursor(&app->ddz, delta);
    } else if (app->screen == SCR_SJ) {
        if (app->sj.phase == SJ_PLAY || app->sj.phase == SJ_BURY)
            sjJumpCursor(&app->sj, delta);
    }
}

void applyStep(App *app, int dir)
{
    if (app->paused) {
        if (dir == 0) app->pauseIndex = (app->pauseIndex + 3) % 4;
        else if (dir == 2) app->pauseIndex = (app->pauseIndex + 1) % 4;
        return;
    }

    switch (app->screen) {
    case SCR_MENU:
        if (dir == 0 || dir == 3) app->menuIndex = (app->menuIndex + 3) % 3;
        else if (dir == 1 || dir == 2) app->menuIndex = (app->menuIndex + 1) % 3;
        break;
    case SCR_RULES:
        if (dir == 1 || dir == 2) app->rulesPage = 1;
        else if (dir == 3 || dir == 0) app->rulesPage = 0;
        break;
    case SCR_DDZ:
        if (app->ddz.phase == DDZ_BID && app->ddz.bidTurn == 0) {
            if (dir == 1 || dir == 2) ddzBidCursorMove(&app->ddz, 1);
            else if (dir == 3 || dir == 0) ddzBidCursorMove(&app->ddz, -1);
        } else if (app->ddz.phase == DDZ_PLAY) {
            if (dir == 1) ddzMoveCursor(&app->ddz, 1);
            else if (dir == 3) ddzMoveCursor(&app->ddz, -1);
        }
        break;
    case SCR_SJ:
        if (app->sj.phase == SJ_DECLARE && app->sj.declCurrentSeat == 0) {
            if (dir == 1 || dir == 2) sjDeclCursorMove(&app->sj, 1);
            else if (dir == 3 || dir == 0) sjDeclCursorMove(&app->sj, -1);
        } else if (app->sj.phase == SJ_PLAY || app->sj.phase == SJ_BURY) {
            if (dir == 1) sjMoveCursor(&app->sj, 1);
            else if (dir == 3) sjMoveCursor(&app->sj, -1);
        }
        break;
    default:
        break;
    }
}

bool handleEvent(App *app, const SDL_Event *e)
{
    if (e->type == SDL_QUIT) return false;
    if (e->type == SDL_KEYDOWN) {
        if (e->key.repeat) return true;
        switch (e->key.keysym.scancode) {
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE:
            actionConfirm(app);
            break;
        case SDL_SCANCODE_BACKSPACE:
            actionBack(app);
            break;
        case SDL_SCANCODE_X:
        case SDL_SCANCODE_H:
            actionHint(app);
            break;
        case SDL_SCANCODE_C:
            actionPlay(app);
            break;
        case SDL_SCANCODE_TAB:
            actionRules(app);
            break;
        case SDL_SCANCODE_Q:
            actionJump(app, -5);
            break;
        case SDL_SCANCODE_E:
            actionJump(app, 5);
            break;
        case SDL_SCANCODE_ESCAPE:
        case SDL_SCANCODE_P:
            actionStart(app);
            break;
        default:
            break;
        }
        return true;
    }
    if (e->type == SDL_CONTROLLERBUTTONDOWN) {
        switch (e->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_A: actionConfirm(app); break;
        case SDL_CONTROLLER_BUTTON_B: actionBack(app); break;
        case SDL_CONTROLLER_BUTTON_X: actionHint(app); break;
        case SDL_CONTROLLER_BUTTON_Y: actionPlay(app); break;
        case SDL_CONTROLLER_BUTTON_START: actionStart(app); break;
        case SDL_CONTROLLER_BUTTON_BACK: actionRules(app); break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: actionJump(app, -5); break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: actionJump(app, 5); break;
        default: break;
        }
    }
    return true;
}

SDL_GameController *openFirstPad(void)
{
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            SDL_GameController *pad = SDL_GameControllerOpen(i);
            if (pad) return pad;
        }
    }
    return NULL;
}

/* Anti-aliasing: with a 2x offscreen target every primitive is rasterized at
   double resolution and then filtered down to the 640x480 window. */
bool aaWanted(void)
{
    return std::getenv("R36S_NO_AA") == NULL;
}

SDL_Texture *createAaTarget(SDL_Renderer *renderer)
{
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_Texture *tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_TARGET,
                                         VIEW_W * 2, VIEW_H * 2);
    return tex;
}

void frameBegin(SDL_Renderer *renderer, SDL_Texture *aaTex)
{
    if (aaTex) {
        SDL_SetRenderTarget(renderer, aaTex);
        SDL_RenderSetLogicalSize(renderer, 0, 0);
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
}

void frameEnd(SDL_Renderer *renderer, SDL_Texture *aaTex)
{
    if (!aaTex) return;
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderSetLogicalSize(renderer, 0, 0);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (SDL_RenderCopy(renderer, aaTex, NULL, NULL) < 0) {
        std::fprintf(stderr, "aa copy failed: %s\n", SDL_GetError());
    }
}

void flushSfx(App *app)
{
    int kind = app->ddz.sfx;
    if (kind) {
        app->ddz.sfx = 0;
        audioPlay(kind);
    }
    kind = app->sj.sfx;
    if (kind) {
        app->sj.sfx = 0;
        audioPlay(kind);
    }
}

int runGame(unsigned seed)
{
    App app;
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    Uint32 flags = SDL_WINDOW_SHOWN;
    if (std::getenv("R36S_FULLSCREEN")) flags |= SDL_WINDOW_FULLSCREEN;
    SDL_Window *window = SDL_CreateWindow("Poker Table", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, VIEW_W, VIEW_H,
                                          flags);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    SDL_RaiseWindow(window);
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    bool aa = aaWanted();
    setPixelScale(aa ? 2 : 1);
    SDL_Texture *aaTex = NULL;
    if (aa) {
        aaTex = createAaTarget(renderer);
        if (!aaTex) setPixelScale(1);
    }

    std::memset(&app, 0, sizeof(app));
    app.screen = SCR_MENU;
    app.menuIndex = 0;
    app.running = 1;
    app.seed = seed;
    app.move.dir = -1;
    app.pad = openFirstPad();

    textInit(renderer);
    audioInit();

    Uint64 prev = SDL_GetTicks64();
    while (app.running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (!handleEvent(&app, &e)) app.running = 0;
        }
        if (!app.running) break;

        Uint64 now = SDL_GetTicks64();
        int dtMs = (int)(now - prev);
        prev = now;
        if (dtMs < 0) dtMs = 0;
        if (dtMs > 120) dtMs = 120;

        int dir = readDirection(&app);
        int steps = feedRepeat(&app.move, dir, dtMs);
        for (int i = 0; i < steps; ++i) applyStep(&app, dir);

        if (!app.paused) {
            if (app.screen == SCR_DDZ) ddzUpdate(&app.ddz, dtMs);
            else if (app.screen == SCR_SJ) sjUpdate(&app.sj, dtMs);
        }
        flushSfx(&app);

        frameBegin(renderer, aaTex);
        SDL_SetRenderDrawColor(renderer, 6, 10, 8, 255);
        SDL_RenderClear(renderer);
        if (app.screen == SCR_MENU) renderMenu(renderer, app.menuIndex);
        else if (app.screen == SCR_RULES) renderRules(renderer, app.rulesPage);
        else if (app.screen == SCR_DDZ) renderDdz(renderer, &app.ddz);
        else renderSj(renderer, &app.sj);

        if (app.paused) renderPause(renderer, "暂停", app.pauseIndex);
        frameEnd(renderer, aaTex);

        SDL_RenderPresent(renderer);
        SDL_Delay(12);
    }

    audioShutdown();
    if (app.pad) SDL_GameControllerClose(app.pad);
    if (aaTex) SDL_DestroyTexture(aaTex);
    textShutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

/* ---- screenshot state builders ---- */

void forceDdzLandlord(Ddz *d, int seat, int bid)
{
    d->landlord = seat;
    d->bidValue = bid;
    d->highestBid = bid;
    d->highestBidder = seat;
    d->phase = DDZ_PLAY;
    d->turn = seat;
    d->aiTimer = 0;
    d->last.n = 0;
    d->last.combo.type = CMB_NONE;
    d->passCount = 0;
    std::memset(d->action, 0, sizeof(d->action));
    for (int i = 0; i < 3; ++i) d->seatPlay[i].n = 0;
    for (int i = 0; i < 3; ++i)
        d->hands[seat][d->counts[seat]++] = d->bottom[i];
    sortDdzHand(d->hands[seat], d->counts[seat]);
    d->multiplier = 1;
    d->bombs = 0;
    d->spring = 0;
    d->winner = -1;
    d->message[0] = '\0';
    d->messageTimer = 0;
}

void buildDdzPlayState(Ddz *d, unsigned seed)
{
    ddzNewMatch(d, seed);
    forceDdzLandlord(d, 1, 2);
    d->turn = 1;
    d->aiTimer = 0;
    ddzAiAct(d);
    if (d->phase == DDZ_PLAY && d->turn != 0) {
        d->aiTimer = 0;
        ddzAiAct(d);
    }
    d->message[0] = '\0';
    d->messageTimer = 0;
    /* Preselect two adjacent cards so screenshots show raised cards. */
    if (d->counts[0] > 6) {
        d->selected[3] = 1;
        d->selected[4] = 1;
        d->selectedCount = 2;
        d->cursor = 3;
    } else {
        d->cursor = 0;
        ddzClearSelection(d);
    }
}

void buildDdzOverState(Ddz *d, unsigned seed)
{
    ddzNewMatch(d, seed);
    forceDdzLandlord(d, 1, 3);
    int guard = 0;
    while (d->phase == DDZ_PLAY && guard++ < 3000) ddzAiAct(d);
}

void sjRunToBury(Sj *s, unsigned seed)
{
    sjNewMatch(s, seed);
    int guard = 0;
    while (s->phase == SJ_DECLARE && guard++ < 400) {
        if (s->declCurrentSeat == 0) {
            if (s->declOptionCount > 1) {
                s->declCursor = 0;
                sjHumanDeclare(s);
            } else {
                sjUpdate(s, 2000);
            }
        } else {
            sjUpdate(s, 2000);
        }
    }
}

void buildSjDeclareState(Sj *s, unsigned seed)
{
    sjNewMatch(s, seed);
    int guard = 0;
    while (s->phase == SJ_DECLARE && s->declOptionCount <= 1 && guard++ < 80)
        sjNewRound(s);
    s->declCursor = 0;
}

void buildSjBuryState(Sj *s, unsigned seed)
{
    sjRunToBury(s, seed);
    if (s->phase == SJ_BURY) {
        std::memset(s->selected, 0, sizeof(s->selected));
        s->selectedCount = 0;
        for (int i = 0; i < 3; ++i) {
            s->selected[i] = 1;
            ++s->selectedCount;
        }
        s->cursor = 5;
    }
}

void buildSjPlayState(Sj *s, unsigned seed)
{
    sjRunToBury(s, seed);
    if (s->phase == SJ_BURY) sjAiBury(s);
    int guard = 0;
    while (s->phase == SJ_PLAY && s->turn != 0 && guard++ < 20) {
        sjAiAct(s);
        if (s->phase == SJ_TRICK_HOLD) sjUpdate(s, 2000);
    }
    /* Put four cards on the table for the screenshot: seat 0 leads, the
       other three AI seats answer. */
    for (int i = 0; i < 4 && s->phase == SJ_PLAY; ++i) sjAiAct(s);
}

void buildSjOverState(Sj *s, unsigned seed)
{
    buildSjPlayState(s, seed);
    int guard = 0;
    while (s->phase != SJ_OVER && guard++ < 6000) {
        if (s->phase == SJ_TRICK_HOLD) sjUpdate(s, 2000);
        else if (s->phase == SJ_PLAY) sjAiAct(s);
        else if (s->phase == SJ_BURY) sjAiBury(s);
        else if (s->phase == SJ_DECLARE) sjAiAct(s);
        else break;
    }
}

void buildSjFollowState(Sj *s, unsigned seed)
{
    sjRunToBury(s, seed);
    if (s->phase == SJ_BURY) sjAiBury(s);
    if (s->phase == SJ_PLAY) {
        s->leader = 1;
        s->turn = 1;
        std::memset(s->played, 0, sizeof(s->played));
        s->trickPoints = 0;
        sjAiAct(s);
        s->turn = 0;
        s->aiTimer = 0;
    }
    for (int i = 0; i < s->counts[0]; ++i) {
        if (sjLegalCard(s, 0, i)) {
            s->cursor = i;
            break;
        }
    }
}

int runSnapshot(const char *path, const char *screen, unsigned seed, bool aa)
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Window *window = SDL_CreateWindow("snapshot", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, VIEW_W, VIEW_H,
                                          SDL_WINDOW_HIDDEN);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    /* Software renderer keeps snapshots byte-identical across machines. */
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, 0);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    setPixelScale(aa ? 2 : 1);
    SDL_Texture *aaTex = NULL;
    if (aa) {
        aaTex = createAaTarget(renderer);
        if (!aaTex) setPixelScale(1);
    }
    textInit(renderer);

    Ddz ddz;
    Sj sj;
    std::memset(&ddz, 0, sizeof(ddz));
    std::memset(&sj, 0, sizeof(sj));

    frameBegin(renderer, aaTex);
    if (std::strcmp(screen, "menu") == 0) {
        renderMenu(renderer, 0);
    } else if (std::strcmp(screen, "menu2") == 0) {
        renderMenu(renderer, 2);
    } else if (std::strcmp(screen, "rules_ddz") == 0) {
        renderRules(renderer, 0);
    } else if (std::strcmp(screen, "rules_sj") == 0) {
        renderRules(renderer, 1);
    } else if (std::strcmp(screen, "ddz_bid") == 0) {
        ddzNewMatch(&ddz, seed);
        ddz.bidTurn = 0;
        ddz.bidsMade = 1;
        ddz.highestBid = 1;
        ddz.highestBidder = 1;
        ddz.bidCursor = 2;
        ddz.message[0] = '\0';
        ddz.messageTimer = 0;
        renderDdz(renderer, &ddz);
    } else if (std::strcmp(screen, "ddz_play") == 0) {
        buildDdzPlayState(&ddz, seed);
        renderDdz(renderer, &ddz);
    } else if (std::strcmp(screen, "ddz_over") == 0) {
        buildDdzOverState(&ddz, seed);
        renderDdz(renderer, &ddz);
    } else if (std::strcmp(screen, "sj_declare") == 0) {
        buildSjDeclareState(&sj, seed);
        renderSj(renderer, &sj);
    } else if (std::strcmp(screen, "sj_bury") == 0) {
        buildSjBuryState(&sj, seed);
        renderSj(renderer, &sj);
    } else if (std::strcmp(screen, "sj_play") == 0) {
        buildSjPlayState(&sj, seed);
        renderSj(renderer, &sj);
    } else if (std::strcmp(screen, "sj_over") == 0) {
        buildSjOverState(&sj, seed);
        renderSj(renderer, &sj);
    } else if (std::strcmp(screen, "sj_follow") == 0) {
        buildSjFollowState(&sj, seed);
        renderSj(renderer, &sj);
    } else if (std::strcmp(screen, "pause") == 0) {
        buildDdzPlayState(&ddz, seed);
        renderDdz(renderer, &ddz);
        renderPause(renderer, "暂停", 2);
    } else {
        renderMenu(renderer, 0);
    }

    frameEnd(renderer, aaTex);
    bool ok = uiSaveBmp(renderer, path);
    if (!ok) std::fprintf(stderr, "uiSaveBmp failed for %s\n", path);

    if (aaTex) SDL_DestroyTexture(aaTex);
    textShutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}

/* ---- self test ---- */

Card mkCard(int suit, int rank)
{
    Card c;
    c.id = suit * 13 + (rank - 2);
    return c;
}

Card mkJoker(int which)
{
    Card c;
    c.id = 52 + which;
    return c;
}

void addCard(Card *cards, int *n, Card c)
{
    cards[(*n)++] = c;
}

void testCombo(void)
{
    Card c[20];
    int n = 0;

    addCard(c, &n, mkCard(SUIT_SPADE, 3));
    Combo v = comboClassify(c, n);
    check("single three", v.type == CMB_SINGLE && v.key == 3);
    n = 0;

    addCard(c, &n, mkCard(SUIT_SPADE, 14));
    addCard(c, &n, mkCard(SUIT_HEART, 14));
    v = comboClassify(c, n);
    check("pair of aces", v.type == CMB_PAIR && v.key == 14);

    Card pair2[2] = {mkCard(SUIT_SPADE, 2), mkCard(SUIT_HEART, 2)};
    Combo p2 = comboClassify(pair2, 2);
    check("pair of twos sorts above aces", p2.type == CMB_PAIR && p2.key == 15);
    check("pair of twos beats pair of aces", comboBeats(p2, v));

    n = 0;
    addCard(c, &n, mkCard(SUIT_SPADE, 7));
    addCard(c, &n, mkCard(SUIT_HEART, 7));
    addCard(c, &n, mkCard(SUIT_CLUB, 7));
    addCard(c, &n, mkCard(SUIT_DIAMOND, 9));
    v = comboClassify(c, n);
    check("triple with single", v.type == CMB_TRIPLE_ONE && v.key == 7);

    n = 0;
    addCard(c, &n, mkCard(SUIT_SPADE, 5));
    addCard(c, &n, mkCard(SUIT_HEART, 5));
    addCard(c, &n, mkCard(SUIT_CLUB, 5));
    addCard(c, &n, mkCard(SUIT_DIAMOND, 3));
    addCard(c, &n, mkCard(SUIT_SPADE, 3));
    v = comboClassify(c, n);
    check("triple with pair", v.type == CMB_TRIPLE_TWO && v.key == 5);

    n = 0;
    for (int i = 0; i < 5; ++i)
        addCard(c, &n, mkCard(i % 4, 3 + i));
    v = comboClassify(c, n);
    check("straight 3-7", v.type == CMB_STRAIGHT && v.key == 3 && v.len == 5);

    n = 0;
    addCard(c, &n, mkCard(SUIT_SPADE, 10));
    addCard(c, &n, mkCard(SUIT_HEART, 11));
    addCard(c, &n, mkCard(SUIT_CLUB, 12));
    addCard(c, &n, mkCard(SUIT_DIAMOND, 13));
    addCard(c, &n, mkCard(SUIT_SPADE, 14));
    v = comboClassify(c, n);
    check("straight 10-A", v.type == CMB_STRAIGHT && v.key == 10 && v.len == 5);

    n = 0;
    addCard(c, &n, mkCard(SUIT_SPADE, 10));
    addCard(c, &n, mkCard(SUIT_HEART, 11));
    addCard(c, &n, mkCard(SUIT_CLUB, 12));
    addCard(c, &n, mkCard(SUIT_DIAMOND, 13));
    addCard(c, &n, mkCard(SUIT_SPADE, 2));
    check("two cannot join a straight", comboClassify(c, n).type == CMB_NONE);

    n = 0;
    for (int r = 3; r <= 5; ++r) {
        addCard(c, &n, mkCard(SUIT_SPADE, r));
        addCard(c, &n, mkCard(SUIT_HEART, r));
    }
    v = comboClassify(c, n);
    check("pair chain 334455", v.type == CMB_PAIR_STRAIGHT && v.key == 3 &&
                                  v.len == 3);

    n = 0;
    for (int r = 3; r <= 4; ++r) {
        addCard(c, &n, mkCard(SUIT_SPADE, r));
        addCard(c, &n, mkCard(SUIT_HEART, r));
        addCard(c, &n, mkCard(SUIT_CLUB, r));
    }
    v = comboClassify(c, n);
    check("plane 333444", v.type == CMB_PLANE && v.key == 3 && v.len == 2);

    n = 0;
    for (int r = 3; r <= 4; ++r) {
        addCard(c, &n, mkCard(SUIT_SPADE, r));
        addCard(c, &n, mkCard(SUIT_HEART, r));
        addCard(c, &n, mkCard(SUIT_CLUB, r));
    }
    addCard(c, &n, mkCard(SUIT_DIAMOND, 6));
    addCard(c, &n, mkCard(SUIT_SPADE, 7));
    v = comboClassify(c, n);
    check("plane with singles", v.type == CMB_PLANE_SINGLE && v.key == 3 &&
                                   v.len == 2);

    n = 0;
    for (int r = 3; r <= 4; ++r) {
        addCard(c, &n, mkCard(SUIT_SPADE, r));
        addCard(c, &n, mkCard(SUIT_HEART, r));
        addCard(c, &n, mkCard(SUIT_CLUB, r));
    }
    for (int r = 6; r <= 7; ++r) {
        addCard(c, &n, mkCard(SUIT_DIAMOND, r));
        addCard(c, &n, mkCard(SUIT_SPADE, r));
    }
    v = comboClassify(c, n);
    check("plane with pairs", v.type == CMB_PLANE_PAIR && v.key == 3 &&
                                 v.len == 2);

    n = 0;
    for (int i = 0; i < 4; ++i) addCard(c, &n, mkCard(i % 4, 7));
    addCard(c, &n, mkCard(SUIT_SPADE, 3));
    addCard(c, &n, mkCard(SUIT_HEART, 4));
    v = comboClassify(c, n);
    check("four with two singles", v.type == CMB_FOUR_TWO_SINGLE && v.key == 7);

    n = 0;
    for (int i = 0; i < 4; ++i) addCard(c, &n, mkCard(i % 4, 7));
    addCard(c, &n, mkCard(SUIT_SPADE, 3));
    addCard(c, &n, mkCard(SUIT_HEART, 3));
    addCard(c, &n, mkCard(SUIT_SPADE, 4));
    addCard(c, &n, mkCard(SUIT_HEART, 4));
    v = comboClassify(c, n);
    check("four with two pairs", v.type == CMB_FOUR_TWO_PAIR && v.key == 7);

    n = 0;
    for (int i = 0; i < 4; ++i) addCard(c, &n, mkCard(i % 4, 9));
    v = comboClassify(c, n);
    check("bomb", v.type == CMB_BOMB && v.key == 9);
    Combo bomb = v;

    n = 0;
    addCard(c, &n, mkJoker(0));
    addCard(c, &n, mkJoker(1));
    Combo rocket = comboClassify(c, n);
    check("rocket", rocket.type == CMB_ROCKET);
    check("rocket beats bomb", comboBeats(rocket, bomb));

    Card straight[5] = {mkCard(0, 5), mkCard(1, 6), mkCard(2, 7),
                        mkCard(3, 8), mkCard(0, 9)};
    Combo st = comboClassify(straight, 5);
    check("bomb beats straight", comboBeats(bomb, st));

    Card st2[5] = {mkCard(0, 6), mkCard(1, 7), mkCard(2, 8),
                   mkCard(3, 9), mkCard(0, 10)};
    Combo stB = comboClassify(st2, 5);
    check("bigger straight wins", comboBeats(stB, st));
    check("different straight lengths do not compare",
          !comboBeats(Combo{CMB_STRAIGHT, 10, 6}, Combo{CMB_STRAIGHT, 9, 5}));
}

void testDdz(void)
{
    Ddz d;
    ddzNewMatch(&d, 20261213u);
    check("ddz deals 17/17/17", d.counts[0] == 17 && d.counts[1] == 17 &&
                                    d.counts[2] == 17);
    bool seen[54];
    std::memset(seen, 0, sizeof(seen));
    int total = 0;
    for (int s = 0; s < 3; ++s) {
        for (int i = 0; i < d.counts[s]; ++i) {
            int id = d.hands[s][i].id;
            check("ddz card id in range", id >= 0 && id < 54);
            if (id >= 0 && id < 54) {
                seen[id] = true;
                ++total;
            }
        }
    }
    for (int i = 0; i < 3; ++i) {
        int id = d.bottom[i].id;
        if (id >= 0 && id < 54) {
            seen[id] = true;
            ++total;
        }
    }
    check("ddz deals 54 unique cards", total == 54 && seen[0] && seen[53]);
    bool allSeen = true;
    for (int i = 0; i < 54; ++i)
        if (!seen[i]) allSeen = false;
    check("every ddz card is dealt once", allSeen);

    /* All pass -> redeal. */
    ddzNewMatch(&d, 7u);
    int first = d.bidTurn;
    check("first bid seat is valid", first >= 0 && first < 3);
    check("first pass accepted", ddzBid(&d, first, 0));
    check("second pass accepted", ddzBid(&d, (first + 1) % 3, 0));
    check("third pass accepted", ddzBid(&d, (first + 2) % 3, 0));
    check("all pass triggers a redeal", d.phase == DDZ_REDEAL);
    ddzUpdate(&d, 4000);
    check("redeal returns to bidding", d.phase == DDZ_BID);

    /* Three points ends bidding immediately. */
    ddzNewMatch(&d, 8u);
    int seat = d.bidTurn;
    check("three point bid accepted", ddzBid(&d, seat, 3));
    check("landlord gets the bottom", d.landlord == seat &&
                                          d.counts[seat] == 20);
    check("landlord leads", d.phase == DDZ_PLAY && d.turn == seat);

    /* A human single is legal; two unrelated cards are not. */
    ddzNewMatch(&d, 11u);
    forceDdzLandlord(&d, 0, 2);
    d.turn = 0;
    d.cursor = 0;
    ddzClearSelection(&d);
    d.selected[0] = 1;
    d.selectedCount = 1;
    int before = d.counts[0];
    check("human can lead a single", ddzPlaySelected(&d));
    check("playing one card removes it", d.counts[0] == before - 1);
    check("played card becomes the lead", d.last.n == 1 && d.lastOwner == 0);

    ddzNewMatch(&d, 12u);
    forceDdzLandlord(&d, 0, 2);
    d.turn = 0;
    ddzClearSelection(&d);
    int other = -1;
    for (int i = 1; i < d.counts[0]; ++i) {
        if (ddzValue(d.hands[0][i]) != ddzValue(d.hands[0][0])) {
            other = i;
            break;
        }
    }
    if (other >= 0) {
        d.selected[0] = 1;
        d.selected[other] = 1;
        d.selectedCount = 2;
        check("mixed two cards are refused", !ddzPlaySelected(&d));
        check("refusal plays the error sound", d.sfx == 4);
    }

    /* Two passes give the trick back to its owner. */
    ddzNewMatch(&d, 13u);
    forceDdzLandlord(&d, 0, 1);
    d.turn = 0;
    d.last.n = 1;
    d.last.combo.type = CMB_SINGLE;
    d.last.combo.key = 3;
    d.lastOwner = 2;
    d.passCount = 1;
    d.action[0] = 0;
    ddzPass(&d);
    check("second pass clears the trick", d.last.n == 0 && d.passCount == 0);
    check("trick returns to its owner", d.turn == 2);

    /* AI self-play finishes, never makes an illegal play and conserves cards. */
    for (unsigned seed = 1; seed <= 8; ++seed) {
        ddzNewMatch(&d, seed);
        int guard = 0;
        while (d.phase != DDZ_OVER && guard++ < 2000) {
            if (d.phase == DDZ_REDEAL) ddzUpdate(&d, 5000);
            else ddzAiAct(&d);
        }
        check("ddz self-play finishes", d.phase == DDZ_OVER);
        check("ddz AI never makes an illegal play", d.aiErrors == 0);
        int left = d.counts[0] + d.counts[1] + d.counts[2];
        check("ddz cards are conserved", left + d.cardsPlayed == 54);
        check("ddz result has a winner", d.winner >= 0 && d.winner < 3);
        check("ddz score moved", d.points > 0);
    }
}

void testSj(void)
{
    Sj s;
    sjNewMatch(&s, 20261213u);
    check("sj deals 25 cards each", s.counts[0] == 25 && s.counts[1] == 25 &&
                                        s.counts[2] == 25 && s.counts[3] == 25);
    check("sj has eight bottom cards", s.bottomCount == 8);
    int idCount[54];
    std::memset(idCount, 0, sizeof(idCount));
    int total = 0;
    for (int seat = 0; seat < 4; ++seat) {
        for (int i = 0; i < s.counts[seat]; ++i) {
            int id = s.hands[seat][i].id;
            if (id >= 0 && id < 54) ++idCount[id];
            ++total;
        }
    }
    for (int i = 0; i < s.bottomCount; ++i) {
        int id = s.bottom[i].id;
        if (id >= 0 && id < 54) ++idCount[id];
        ++total;
    }
    bool twice = true;
    for (int i = 0; i < 54; ++i)
        if (idCount[i] != 2) twice = false;
    check("sj uses two full decks", total == 108 && twice);

    std::memset(&s, 0, sizeof(s));
    s.phase = SJ_PLAY;
    s.levelRank = 2;
    s.trumpSuit = SUIT_HEART;
    s.dealerSeat = 0;
    Card h2 = mkCard(SUIT_HEART, 2);
    Card s2 = mkCard(SUIT_SPADE, 2);
    Card hA = mkCard(SUIT_HEART, 14);
    Card sA = mkCard(SUIT_SPADE, 14);
    Card big = mkJoker(1);
    Card small = mkJoker(0);
    check("level cards are trump", sjIsTrump(&s, h2) && sjIsTrump(&s, s2));
    check("trump suit is trump", sjIsTrump(&s, hA));
    check("jokers are trump", sjIsTrump(&s, big) && sjIsTrump(&s, small));
    check("off suit ace is not trump", !sjIsTrump(&s, sA));
    check("trump order big>small>level>ace",
          sjTrumpValue(&s, big) > sjTrumpValue(&s, small) &&
              sjTrumpValue(&s, small) > sjTrumpValue(&s, h2) &&
              sjTrumpValue(&s, h2) > sjTrumpValue(&s, hA));
    check("level card beats trump ace", sjCardBetter(&s, h2, hA));
    check("off suit ace cannot beat trump ace", sjCardBetter(&s, sA, hA) == false);

    /* Follow suit. */
    std::memset(&s, 0, sizeof(s));
    s.phase = SJ_PLAY;
    s.levelRank = 2;
    s.trumpSuit = SUIT_HEART;
    s.leader = 0;
    s.counts[1] = 3;
    s.hands[1][0] = mkCard(SUIT_HEART, 5);
    s.hands[1][1] = mkCard(SUIT_HEART, 13);
    s.hands[1][2] = mkCard(SUIT_SPADE, 3);
    s.trick[0] = mkCard(SUIT_HEART, 6);
    s.played[0] = 1;
    check("must follow the led suit", sjLegalCard(&s, 1, 0) &&
                                          sjLegalCard(&s, 1, 1));
    check("cannot discard while holding the led suit",
          !sjLegalCard(&s, 1, 2));

    s.hands[1][0] = mkCard(SUIT_SPADE, 3);
    s.hands[1][1] = mkCard(SUIT_CLUB, 4);
    s.hands[1][2] = mkCard(SUIT_DIAMOND, 6);
    check("void in the led suit may play anything", sjLegalCard(&s, 1, 2));

    s.hands[1][0] = mkCard(SUIT_SPADE, 2);
    s.hands[1][1] = mkCard(SUIT_HEART, 5);
    s.hands[1][2] = mkCard(SUIT_CLUB, 6);
    s.trick[0] = mkCard(SUIT_HEART, 2);
    check("must follow trump when trump is led", sjLegalCard(&s, 1, 0) &&
                                                      sjLegalCard(&s, 1, 1));
    check("cannot discard when holding trump", !sjLegalCard(&s, 1, 2));

    check("five is five points", sjCardPoints(mkCard(SUIT_SPADE, 5)) == 5);
    check("ten is ten points", sjCardPoints(mkCard(SUIT_SPADE, 10)) == 10);
    check("king is ten points", sjCardPoints(mkCard(SUIT_SPADE, 13)) == 10);

    /* Dealer picks up the bottom and buries eight. */
    sjNewMatch(&s, 5u);
    int guard = 0;
    while (s.phase == SJ_DECLARE && guard++ < 200) sjAiAct(&s);
    check("declaration reaches burying", s.phase == SJ_BURY);
    check("dealer holds 33 before burying", s.counts[s.dealerSeat] == 33);
    check("AI buries eight cards", sjAiBury(&s));
    check("dealer is back to 25", s.counts[s.dealerSeat] == 25);
    check("bottom holds eight", s.bottomCount == 8);
    check("play starts with the dealer", s.phase == SJ_PLAY &&
                                             s.turn == s.dealerSeat);

    /* Full AI rounds. */
    for (unsigned seed = 1; seed <= 5; ++seed) {
        sjNewMatch(&s, seed);
        int steps = 0;
        while (s.phase != SJ_OVER && steps++ < 8000) {
            if (s.phase == SJ_DECLARE) sjAiAct(&s);
            else if (s.phase == SJ_BURY) sjAiBury(&s);
            else if (s.phase == SJ_PLAY) sjAiAct(&s);
            else if (s.phase == SJ_TRICK_HOLD) sjUpdate(&s, 2000);
            else break;
        }
        check("sj round finishes", s.phase == SJ_OVER);
        check("sj defenders score in range",
              s.defensePoints >= 0 && s.defensePoints <= 200);
        int left = s.counts[0] + s.counts[1] + s.counts[2] + s.counts[3];
        check("all sj hands are empty", left == 0);
        check("sj has 25 tricks", s.tricksPlayed == 25);
        check("sj round reports a winner", s.lastWinTeam == 0 || s.lastWinTeam == 1);
        check("sj upgrade is 1-3 levels", s.lastDelta >= 1 && s.lastDelta <= 3);
        check("sj levels stay in range", s.teamLevel[0] >= 2 &&
                                             s.teamLevel[0] <= 14 &&
                                             s.teamLevel[1] >= 2 &&
                                             s.teamLevel[1] <= 14);
    }
}

void runSelfTest(void)
{
    testCombo();
    testDdz();
    testSj();
    std::printf("self-test: %d/%d PASS\n", gPass, gTotal);
}

} // namespace

int main(int argc, char **argv)
{
    const char *snapshot = NULL;
    const char *screen = "menu";
    unsigned seed = 0;
    bool aaFlag = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-test") == 0) {
            runSelfTest();
            return gPass == gTotal ? 0 : 1;
        }
        if (std::strcmp(argv[i], "--snapshot") == 0 && i + 1 < argc) {
            snapshot = argv[++i];
        } else if (std::strcmp(argv[i], "--screen") == 0 && i + 1 < argc) {
            screen = argv[++i];
        } else if (std::strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (unsigned)std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--aa") == 0) {
            aaFlag = true;
        }
    }

    if (snapshot) return runSnapshot(snapshot, screen, seed ? seed : 4242u, aaFlag);
    return runGame(seed);
}
