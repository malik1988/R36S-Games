#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "tetris.h"
#include "render.h"
#include "input.h"
#include "audio.h"

typedef struct {
    Tetris game;
    Screen screen;
    int menuIndex;
    unsigned menuSeed;
    InputState *input;
    TetrisAudio *audio;
} App;

static void drainSfx(App *app)
{
    int param = 0;
    TetrisSfx sfx = tetris_takeSfx(&app->game, &param);
    if (sfx != TETRIS_SFX_NONE) audioPlay(app->audio, sfx, param);
}

/* Anti-aliasing: rasterise at 2x into an offscreen target and filter it down.
   R36S_NO_AA=1 disables it for slower setups. */
static int aaWanted(void)
{
    return getenv("R36S_NO_AA") == NULL;
}

static SDL_Texture *createAaTarget(SDL_Renderer *renderer)
{
    SDL_Texture *tex;
    if (!aaWanted()) return NULL;
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                            SDL_TEXTUREACCESS_TARGET, VIEW_W * 2, VIEW_H * 2);
    if (!tex) {
        fprintf(stderr, "AA target unavailable, using direct rendering: %s\n", SDL_GetError());
    }
    return tex;
}

static void frameBegin(SDL_Renderer *renderer, SDL_Texture *aaTex)
{
    if (!aaTex) return;
    if (SDL_SetRenderTarget(renderer, aaTex) < 0 && getenv("TETRIS_DEBUG_AA")) {
        fprintf(stderr, "AA SetRenderTarget failed: %s\n", SDL_GetError());
    }
    /* Keep the 640x480 logical scene: SDL rasterises it at the target's 2x
       output size, then frameEnd filters it back down to the window. */
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);
}

static void frameEnd(SDL_Renderer *renderer, SDL_Texture *aaTex)
{
    if (!aaTex) {
        SDL_RenderPresent(renderer);
        return;
    }
    SDL_SetRenderTarget(renderer, NULL);
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);
    if (SDL_RenderCopy(renderer, aaTex, NULL, NULL) < 0 && getenv("TETRIS_DEBUG_AA")) {
        fprintf(stderr, "AA RenderCopy failed: %s\n", SDL_GetError());
    }
    SDL_RenderPresent(renderer);
}

static void onAction(InputAction action, void *user)
{
    App *app = (App *)user;
    Tetris *g = &app->game;
    switch (action) {
    case ACT_LEFT:
        if (app->screen == SCREEN_PLAY) tetris_move(g, -1, 0);
        break;
    case ACT_RIGHT:
        if (app->screen == SCREEN_PLAY) tetris_move(g, 1, 0);
        break;
    case ACT_SOFTDROP:
        if (app->screen == SCREEN_PLAY) tetris_softDrop(g);
        break;
    case ACT_HARDDROP:
        if (app->screen == SCREEN_PLAY) tetris_hardDrop(g);
        break;
    case ACT_ROT_CW:
        if (app->screen == SCREEN_PLAY) tetris_rotate(g, 1);
        break;
    case ACT_ROT_CCW:
        if (app->screen == SCREEN_PLAY) tetris_rotate(g, -1);
        break;
    case ACT_HOLD:
        if (app->screen == SCREEN_PLAY) tetris_hold(g);
        break;
    case ACT_PAUSE:
        if (app->screen == SCREEN_PLAY) {
            app->screen = SCREEN_PAUSE;
            tetris_togglePause(g);
        } else if (app->screen == SCREEN_PAUSE) {
            app->screen = SCREEN_PLAY;
            tetris_togglePause(g);
        }
        break;
    case ACT_CONFIRM:
        if (app->screen == SCREEN_MENU) {
            app->screen = SCREEN_PLAY;
        } else if (app->screen == SCREEN_OVER) {
            app->screen = SCREEN_MENU;
            app->menuSeed = (unsigned)SDL_GetTicks();
            tetris_init(g, (TetrisMode)app->menuIndex, app->menuSeed);
        }
        break;
    case ACT_MENU_UP:
        if (app->screen == SCREEN_MENU) {
            app->menuIndex = (app->menuIndex + 2) % 3;
            tetris_init(g, (TetrisMode)app->menuIndex, app->menuSeed);
        }
        break;
    case ACT_MENU_DOWN:
        if (app->screen == SCREEN_MENU) {
            app->menuIndex = (app->menuIndex + 1) % 3;
            tetris_init(g, (TetrisMode)app->menuIndex, app->menuSeed);
        }
        break;
    default:
        break;
    }
    drainSfx(app);
}

static int handleEvent(App *app, const SDL_Event *e)
{
    int repeat = 0;
    if (e->type == SDL_QUIT) return 0;
    if (e->type == SDL_KEYDOWN) repeat = e->key.repeat;

    if (e->type == SDL_KEYDOWN || e->type == SDL_KEYUP) {
        int down = (e->type == SDL_KEYDOWN);
        SDL_Keycode k = e->key.keysym.sym;
        switch (k) {
        case SDLK_LEFT:
        case SDLK_a:
            if (down && !repeat && app->screen == SCREEN_PLAY) onAction(ACT_LEFT, app);
            inputSet(app->input, 0, down);
            break;
        case SDLK_RIGHT:
        case SDLK_d:
            if (down && !repeat && app->screen == SCREEN_PLAY) onAction(ACT_RIGHT, app);
            inputSet(app->input, 1, down);
            break;
        case SDLK_DOWN:
        case SDLK_s:
            if (down && !repeat && app->screen == SCREEN_PLAY) onAction(ACT_SOFTDROP, app);
            inputSet(app->input, 2, down);
            break;
        case SDLK_UP:
        case SDLK_w:
            if (!down || !repeat) {
                if (app->screen == SCREEN_MENU) onAction(ACT_MENU_UP, app);
                else if (down) onAction(ACT_ROT_CW, app);
            }
            break;
        case SDLK_x:
            if (down && !repeat) onAction(ACT_ROT_CW, app);
            break;
        case SDLK_z:
        case SDLK_q:
            if (down && !repeat) onAction(ACT_ROT_CCW, app);
            break;
        case SDLK_SPACE:
            if (down && !repeat) onAction(ACT_HARDDROP, app);
            break;
        case SDLK_c:
        case SDLK_LSHIFT:
            if (down && !repeat) onAction(ACT_HOLD, app);
            break;
        case SDLK_ESCAPE:
        case SDLK_p:
            if (down && !repeat) onAction(ACT_PAUSE, app);
            break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (down && !repeat) onAction(ACT_CONFIRM, app);
            break;
        case SDLK_F4:
            if (down) return 0;
            break;
        default:
            break;
        }
        return 1;
    }

    if (e->type == SDL_CONTROLLERBUTTONDOWN || e->type == SDL_CONTROLLERBUTTONUP) {
        int down = (e->type == SDL_CONTROLLERBUTTONDOWN);
        int b = e->cbutton.button;
        if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) {
            if (down && app->screen == SCREEN_PLAY) onAction(ACT_LEFT, app);
            inputSet(app->input, 0, down);
        } else if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) {
            if (down && app->screen == SCREEN_PLAY) onAction(ACT_RIGHT, app);
            inputSet(app->input, 1, down);
        } else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
            if (down && app->screen == SCREEN_PLAY) onAction(ACT_SOFTDROP, app);
            inputSet(app->input, 2, down);
        }
        else if (down) {
            if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) {
                if (app->screen == SCREEN_MENU) onAction(ACT_MENU_UP, app);
                else onAction(ACT_ROT_CW, app);
            } else if (b == SDL_CONTROLLER_BUTTON_A) {
                if (app->screen == SCREEN_MENU) onAction(ACT_CONFIRM, app);
                else onAction(ACT_ROT_CW, app);
            } else if (b == SDL_CONTROLLER_BUTTON_B) onAction(ACT_HARDDROP, app);
            else if (b == SDL_CONTROLLER_BUTTON_X) onAction(ACT_HOLD, app);
            else if (b == SDL_CONTROLLER_BUTTON_Y) onAction(ACT_ROT_CCW, app);
            else if (b == SDL_CONTROLLER_BUTTON_START) onAction(ACT_PAUSE, app);
        }
        return 1;
    }
    return 1;
}

static int runGame(unsigned seed, TetrisMode startMode)
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_GameController *pad = NULL;
    App app;
    int i;
    int running = 1;
    Uint64 prev;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    /* Scale quality is read when textures/renderer are created. */
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    window = SDL_CreateWindow("R36S Tetris", SDL_WINDOWPOS_CENTERED,
                              SDL_WINDOWPOS_CENTERED, VIEW_W, VIEW_H, SDL_WINDOW_SHOWN);
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);
    SDL_Texture *aaTex = createAaTarget(renderer);

    for (i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad) break;
        }
    }

    memset(&app, 0, sizeof(app));
    app.input = inputCreate();
    app.audio = audioCreate();
    app.screen = SCREEN_MENU;
    app.menuIndex = (int)startMode;
    app.menuSeed = seed ? seed : (unsigned)SDL_GetTicks();
    tetris_init(&app.game, startMode, app.menuSeed);

    prev = SDL_GetTicks64();
    while (running) {
        SDL_Event e;
        Uint64 now;
        int dt;
        while (SDL_PollEvent(&e)) {
            if (!handleEvent(&app, &e)) running = 0;
        }
        if (!running) break;
        now = SDL_GetTicks64();
        dt = (int)(now - prev);
        prev = now;
        if (dt < 0) dt = 0;
        if (dt > 100) dt = 100;

        if (app.screen == SCREEN_PLAY) {
            inputUpdate(app.input, dt, onAction, &app);
            tetris_tick(&app.game, dt);
            if (app.game.gameOver) app.screen = SCREEN_OVER;
            drainSfx(&app);
        }
        frameBegin(renderer, aaTex);
        renderFrame(renderer, &app.game, app.screen, app.menuIndex);
        frameEnd(renderer, aaTex);
        SDL_Delay(2);
    }

    if (aaTex) SDL_DestroyTexture(aaTex);
    if (pad) SDL_GameControllerClose(pad);
    audioDestroy(app.audio);
    inputDestroy(app.input);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

static int runSnapshot(const char *path, TetrisMode mode)
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    Tetris g;
    int x, y;
    int ok;
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    window = SDL_CreateWindow("snapshot", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              VIEW_W, VIEW_H, SDL_WINDOW_HIDDEN);
    if (!window) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);
    SDL_Texture *aaTex = createAaTarget(renderer);
    tetris_init(&g, mode, 4242);
    for (y = 0; y < 4; ++y) {
        for (x = 0; x < TETRIS_BOARD_W; ++x) {
            if ((x + y) % 4 != 0) g.grid[21 - y][x] = (x + y) % 7 + 1;
        }
    }
    g.score = 12400;
    g.lines = 23;
    g.level = 3;
    frameBegin(renderer, aaTex);
    renderFrame(renderer, &g, SCREEN_PLAY, 0);
    frameEnd(renderer, aaTex);
    ok = renderSaveBmp(renderer, path);
    if (!ok) fprintf(stderr, "renderSaveBmp failed for %s\n", path);
    if (aaTex) SDL_DestroyTexture(aaTex);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}

static int g_total;
static int g_pass;

static void countAction(InputAction action, void *user)
{
    (void)action;
    ++*(int *)user;
}

static void check(const char *name, int ok)
{
    ++g_total;
    if (ok) ++g_pass;
    else fprintf(stderr, "FAIL: %s\n", name);
}

static int boardEmpty(const Tetris *g)
{
    int x, y;
    for (y = 0; y < TETRIS_BOARD_H; ++y) {
        for (x = 0; x < TETRIS_BOARD_W; ++x) {
            if (g->grid[y][x] != TETRIS_EMPTY) return 0;
        }
    }
    return 1;
}

static int occupiedCells(const Tetris *g)
{
    int x, y, n = 0;
    for (y = 0; y < TETRIS_BOARD_H; ++y) {
        for (x = 0; x < TETRIS_BOARD_W; ++x) {
            if (g->grid[y][x] != TETRIS_EMPTY) ++n;
        }
    }
    return n;
}

static void runSelfTest(void)
{
    Tetris g;
    int i, x, y;
    int seen[8];
    int types[7];
    int count;

    tetris_init(&g, TETRIS_MODE_MARATHON, 12345);
    check("init board is empty", boardEmpty(&g));
    check("init next queue is filled", g.next[0] >= TETRIS_I && g.next[TETRIS_NEXT_COUNT - 1] <= TETRIS_L);
    check("init level is 1", g.level == 1);

    memset(seen, 0, sizeof(seen));
    for (i = 0; i < 7; ++i) {
        types[i] = g.type;
        tetris_hardDrop(&g);
    }
    for (i = 0; i < 7; ++i) seen[types[i]] = 1;
    count = 0;
    for (i = TETRIS_I; i <= TETRIS_L; ++i) count += seen[i];
    check("7-bag yields all 7 pieces", count == 7);

    tetris_init(&g, TETRIS_MODE_MARATHON, 777);
    x = g.x;
    y = g.y;
    for (i = 0; i < 4; ++i) tetris_rotate(&g, 1);
    check("four rotations return to spawn", g.rot == 0 && g.x == x && g.y == y);

    tetris_init(&g, TETRIS_MODE_MARATHON, 778);
    g.type = TETRIS_I;
    g.rot = 0;
    g.x = 3;
    g.y = 5;
    for (i = 0; i < 4; ++i) tetris_rotate(&g, 1);
    check("I piece SRS rotation closes", g.rot == 0 && g.x == 3 && g.y == 5);

    tetris_init(&g, TETRIS_MODE_MARATHON, 779);
    g.type = TETRIS_T;
    g.rot = 0;
    g.x = 0;
    g.y = 10;
    g.grid[10][1] = TETRIS_J;
    g.grid[11][1] = TETRIS_J;
    check("SRS wall kick near left edge", tetris_rotate(&g, 1) && g.rot == 1);

    tetris_init(&g, TETRIS_MODE_MARATHON, 780);
    for (x = 0; x < TETRIS_BOARD_W; ++x) g.grid[21][x] = TETRIS_L;
    tetris_hardDrop(&g);
    check("single clear increments lines", g.lines == 1);
    check("single clear awards score", g.score >= 100);

    tetris_init(&g, TETRIS_MODE_MARATHON, 781);
    for (y = 18; y < 22; ++y) {
        for (x = 0; x < TETRIS_BOARD_W; ++x) g.grid[y][x] = TETRIS_L;
    }
    tetris_hardDrop(&g);
    check("tetris clears four lines", g.lines == 4 && g.score >= 800);

    tetris_init(&g, TETRIS_MODE_MARATHON, 782);
    i = g.type;
    tetris_hold(&g);
    check("hold stores current piece", g.hold == i);
    y = g.hold;
    tetris_hold(&g);
    check("hold blocked before lock", g.hold == y);

    tetris_init(&g, TETRIS_MODE_MARATHON, 783);
    while (tetris_move(&g, 0, 1)) { }
    tetris_tick(&g, 100);
    check("lock delay defers lock", occupiedCells(&g) == 0);
    for (i = 0; i < 5; ++i) tetris_tick(&g, 100);
    check("lock delay expires", occupiedCells(&g) == 4);

    tetris_init(&g, TETRIS_MODE_MARATHON, 784);
    for (x = 3; x <= 6; ++x) {
        g.grid[0][x] = TETRIS_J;
        g.grid[1][x] = TETRIS_J;
    }
    tetris_hardDrop(&g);
    check("blocked spawn ends game", g.gameOver == 1);

    tetris_init(&g, TETRIS_MODE_SPRINT, 785);
    g.lines = 39;
    for (x = 0; x < TETRIS_BOARD_W; ++x) g.grid[21][x] = TETRIS_L;
    tetris_hardDrop(&g);
    tetris_tick(&g, 16);
    check("sprint ends at 40 lines", g.gameOver == 1 && g.lines == 40);

    tetris_init(&g, TETRIS_MODE_MARATHON, 786);
    tetris_togglePause(&g);
    tetris_tick(&g, 100);
    check("pause freezes clock", g.elapsedMs == 0);
    tetris_togglePause(&g);
    tetris_tick(&g, 100);
    check("resume advances clock", g.elapsedMs == 100);

    tetris_init(&g, TETRIS_MODE_MARATHON, 787);
    {
        int ghost[4][2];
        int maxY = -9;
        tetris_ghostCells(&g, ghost);
        for (i = 0; i < 4; ++i) if (ghost[i][1] > maxY) maxY = ghost[i][1];
        check("ghost rests on the floor", maxY >= 18);
    }

    tetris_init(&g, TETRIS_MODE_MARATHON, 788);
    i = g.next[0];
    y = g.next[1];
    tetris_hardDrop(&g);
    check("next preview matches spawned piece", g.type == i);
    check("next queue advances in order", g.next[0] == y);

    {
        InputState *in = inputCreate();
        int calls = 0;
        inputSet(in, 0, 1);
        inputUpdate(in, 16, countAction, &calls);
        check("DAS waits before auto-repeat", calls == 0);
        inputUpdate(in, 150, countAction, &calls);
        check("DAS fires once", calls == 1);
        inputUpdate(in, 80, countAction, &calls);
        check("ARR repeats every 40ms", calls == 3);
        inputSet(in, 0, 0);
        inputDestroy(in);
    }

    printf("self-test: %d/%d PASS\n", g_pass, g_total);
}

int main(int argc, char **argv)
{
    const char *snapshotPath = NULL;
    unsigned seed = 0;
    TetrisMode mode = TETRIS_MODE_MARATHON;
    int i;
    for (i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--self-test") == 0) {
            runSelfTest();
            return g_pass == g_total ? 0 : 1;
        }
        if (strcmp(argv[i], "--snapshot") == 0 && i + 1 < argc) {
            snapshotPath = argv[++i];
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (unsigned)atoi(argv[++i]);
        } else if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            const char *m = argv[++i];
            if (strcmp(m, "sprint") == 0) mode = TETRIS_MODE_SPRINT;
            else if (strcmp(m, "zen") == 0) mode = TETRIS_MODE_ZEN;
            else mode = TETRIS_MODE_MARATHON;
        }
    }
    if (snapshotPath) return runSnapshot(snapshotPath, mode);
    return runGame(seed, mode);
}
