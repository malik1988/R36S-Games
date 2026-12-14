#include "audio.h"
#include "game.h"
#include "renderer.h"
#include "text.h"

#include <SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

struct Repeat {
    int dir;
    int acc;
    int repeating;
};

struct App {
    Game game;
    SDL_GameController *pad;
    int running;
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

/* 0 up, 1 right, 2 down, 3 left, -1 none. Returns how many steps to apply this
   frame, using a key-repeat curve for held directions. */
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

void applyMenuStep(Game *g, int dir)
{
    if (dir == 0 || dir == 2) {
        g->menuIndex = (g->menuIndex + 1) % 2;
    } else if (dir == 1 && g->menuIndex == 0) {
        if (g->menuDifficulty < DIFF_HARD) ++g->menuDifficulty;
    } else if (dir == 3 && g->menuIndex == 0) {
        if (g->menuDifficulty > DIFF_EASY) --g->menuDifficulty;
    }
}

void applyPlayStep(Game *g, int dir)
{
    switch (dir) {
    case 0: gameMoveCursor(g, 0, -1); break;
    case 1: gameMoveCursor(g, 1, 0); break;
    case 2: gameMoveCursor(g, 0, 1); break;
    case 3: gameMoveCursor(g, -1, 0); break;
    default: break;
    }
}

void applyPauseStep(Game *g, int dir)
{
    if (dir == 0) {
        g->pauseIndex = (g->pauseIndex + PAUSE_ITEM_COUNT - 1) % PAUSE_ITEM_COUNT;
    } else if (dir == 2) {
        g->pauseIndex = (g->pauseIndex + 1) % PAUSE_ITEM_COUNT;
    }
}

void applyStep(App *app, int dir)
{
    Game *g = &app->game;
    if (g->phase == PHASE_MENU) applyMenuStep(g, dir);
    else if (g->phase == PHASE_PLAY) applyPlayStep(g, dir);
    else if (g->phase == PHASE_PAUSE) applyPauseStep(g, dir);
}

void resumeGame(App *app)
{
    app->game.phase = PHASE_PLAY;
    app->game.pauseIndex = PAUSE_RESUME;
}

void openPauseMenu(App *app)
{
    app->game.phase = PHASE_PAUSE;
    app->game.pauseIndex = PAUSE_RESUME;
}

void actionConfirm(App *app)
{
    Game *g = &app->game;
    switch (g->phase) {
    case PHASE_MENU:
        gameStartMatch(g);
        break;
    case PHASE_PLAY:
        if (!gameHumanTurn(g)) {
            g->sfx = SFX_BAD;
            break;
        }
        gamePlaceStone(g, g->cursorX, g->cursorY);
        break;
    case PHASE_OVER:
        gameRestart(g);
        break;
    case PHASE_PAUSE:
        switch (g->pauseIndex) {
        case PAUSE_RESUME: resumeGame(app); break;
        case PAUSE_RESTART: gameRestart(g); break;
        case PAUSE_MENU: g->phase = PHASE_MENU; break;
        default: app->running = 0; break;
        }
        break;
    default:
        break;
    }
}

void actionBack(App *app)
{
    Game *g = &app->game;
    switch (g->phase) {
    case PHASE_MENU:
        app->running = 0;
        break;
    case PHASE_PLAY:
        gameUndo(g);
        break;
    case PHASE_OVER:
        g->phase = PHASE_MENU;
        break;
    case PHASE_PAUSE:
        resumeGame(app);
        break;
    default:
        break;
    }
}

void actionHint(App *app)
{
    if (app->game.phase == PHASE_PLAY) gameRequestHint(&app->game);
}

void actionRestart(App *app)
{
    if (app->game.phase == PHASE_PLAY || app->game.phase == PHASE_PAUSE ||
        app->game.phase == PHASE_OVER) {
        gameRestart(&app->game);
    }
}

void actionStart(App *app)
{
    Game *g = &app->game;
    switch (g->phase) {
    case PHASE_MENU:
        app->running = 0;
        break;
    case PHASE_PLAY:
        openPauseMenu(app);
        break;
    case PHASE_PAUSE:
        resumeGame(app);
        break;
    case PHASE_OVER:
        g->phase = PHASE_MENU;
        break;
    default:
        break;
    }
}

void flushSfx(App *app)
{
    int sfx = app->game.sfx;
    if (sfx == SFX_NONE) return;
    app->game.sfx = SFX_NONE;
    if (sfx == SFX_WIN) {
        bool playerWon = app->game.mode == MODE_VERSUS ||
                         app->game.winner == CELL_BLACK;
        audioPlay(playerWon ? 2 : 3);
    } else {
        audioPlay(sfx);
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
        case SDL_SCANCODE_H:
            actionHint(app);
            break;
        case SDL_SCANCODE_R:
            actionRestart(app);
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
        case SDL_CONTROLLER_BUTTON_Y: actionRestart(app); break;
        case SDL_CONTROLLER_BUTTON_START: actionStart(app); break;
        case SDL_CONTROLLER_BUTTON_BACK: actionBack(app); break;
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

/* Builds a deterministic middle-game position for screenshots. */
void buildDemoPosition(Game *g)
{
    static const int moves[24][2] = {
        {7, 7},  {8, 8},  {6, 7},  {8, 7},  {6, 8},  {9, 6},
        {5, 9},  {7, 8},  {6, 6},  {8, 6},  {9, 8},  {4, 7},
        {7, 6},  {5, 7},  {9, 7},  {10, 7}, {5, 8},  {4, 8},
        {7, 9},  {8, 9},  {6, 9},  {9, 9},  {5, 6},  {6, 5}};

    g->mode = MODE_VERSUS;
    g->phase = PHASE_PLAY;
    for (int i = 0; i < 24; ++i) {
        if (!gamePlaceStone(g, moves[i][0], moves[i][1])) break;
    }
    g->placeAnim = 0;
    g->pulseMs = 0;
}

void buildWinPosition(Game *g)
{
    static const int moves[9][2] = {
        {5, 7}, {5, 8}, {6, 7}, {6, 8}, {7, 7},
        {7, 8}, {8, 7}, {8, 8}, {9, 7}};

    g->mode = MODE_VERSUS;
    g->phase = PHASE_PLAY;
    for (int i = 0; i < 9; ++i) {
        if (!gamePlaceStone(g, moves[i][0], moves[i][1])) break;
    }
    g->placeAnim = 0;
    g->pulseMs = 0;
}

int runSnapshot(const char *path, const char *screen, unsigned seed, bool gpu)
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
    SDL_Renderer *renderer = NULL;
    if (gpu) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);
    textInit(renderer);

    Game game;
    gameInit(&game, seed ? seed : 4242u);

    if (std::strcmp(screen, "menu2p") == 0) {
        game.menuIndex = 1;
        game.menuDifficulty = DIFF_HARD;
    } else if (std::strcmp(screen, "play") == 0) {
        buildDemoPosition(&game);
        game.mode = MODE_SINGLE;
        game.difficulty = DIFF_NORMAL;
        game.cursorX = 9;
        game.cursorY = 5;
    } else if (std::strcmp(screen, "play2p") == 0) {
        buildDemoPosition(&game);
        game.cursorX = 9;
        game.cursorY = 5;
    } else if (std::strcmp(screen, "hint") == 0) {
        buildDemoPosition(&game);
        game.mode = MODE_SINGLE;
        game.difficulty = DIFF_HARD;
        game.cursorX = 10;
        game.cursorY = 9;
        game.hintX = 9;
        game.hintY = 5;
        game.hintTimer = 4000;
    } else if (std::strcmp(screen, "pause") == 0) {
        buildDemoPosition(&game);
        game.mode = MODE_SINGLE;
        game.difficulty = DIFF_NORMAL;
        game.phase = PHASE_PAUSE;
        game.pauseIndex = PAUSE_RESTART;
    } else if (std::strcmp(screen, "over") == 0) {
        buildWinPosition(&game);
        game.mode = MODE_SINGLE;
        game.difficulty = DIFF_NORMAL;
    } else if (std::strcmp(screen, "over2p") == 0) {
        buildWinPosition(&game);
        game.mode = MODE_VERSUS;
    } else {
        game.phase = PHASE_MENU;
        game.menuIndex = 0;
        game.menuDifficulty = DIFF_NORMAL;
    }

    renderFrame(renderer, &game);
    bool ok = renderSaveBmp(renderer, path);
    if (!ok) std::fprintf(stderr, "renderSaveBmp failed for %s\n", path);

    textShutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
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
    SDL_Window *window = SDL_CreateWindow("Gomoku", SDL_WINDOWPOS_CENTERED,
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
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);

    bool debug = std::getenv("GOMOKU_DEBUG") != NULL;
    if (debug) {
        SDL_RendererInfo info;
        SDL_GetRendererInfo(renderer, &info);
        int ww = 0;
        int wh = 0;
        SDL_GetWindowSize(window, &ww, &wh);
        std::fprintf(stderr, "debug: renderer=%s window=%dx%d\n",
                     info.name ? info.name : "?", ww, wh);
        std::fflush(stderr);
    }

    std::memset(&app, 0, sizeof(app));
    app.seed = seed;
    app.running = 1;
    app.move.dir = -1;
    app.pad = openFirstPad();
    if (debug) {
        std::fprintf(stderr, "debug: pad=%s\n", app.pad ? "open" : "none");
        std::fflush(stderr);
    }

    textInit(renderer);
    audioInit();
    gameInit(&app.game, seed ? seed : (unsigned)SDL_GetTicks());
    if (debug) {
        std::fprintf(stderr, "debug: audio+game ready\n");
        std::fflush(stderr);
    }

    Uint64 prev = SDL_GetTicks64();
    int frames = 0;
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

        gameUpdate(&app.game, dtMs);
        flushSfx(&app);

        renderFrame(renderer, &app.game);
        SDL_RenderPresent(renderer);
        if (debug && frames < 3) {
            std::fprintf(stderr, "debug: frame %d drawn\n", frames);
            std::fflush(stderr);
        }
        ++frames;
        SDL_Delay(12);
    }

    audioShutdown();
    if (app.pad) SDL_GameControllerClose(app.pad);
    textShutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

void runSelfTest(void)
{
    Game g;

    gameInit(&g, 20261211u);
    check("menu is the first screen", g.phase == PHASE_MENU);
    check("menu defaults to single player", g.menuIndex == 0);
    check("menu defaults to normal difficulty", g.menuDifficulty == DIFF_NORMAL);
    check("board starts empty", g.moveCount == 0 && g.turn == CELL_BLACK);
    check("cursor starts at the centre", g.cursorX == 7 && g.cursorY == 7);

    /* Horizontal five. */
    gameInit(&g, 1);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    for (int i = 0; i < 5; ++i) {
        gamePlaceStone(&g, 5 + i, 7);
        if (i < 4) gamePlaceStone(&g, i, 0);
    }
    check("horizontal five wins", g.winner == CELL_BLACK && g.phase == PHASE_OVER);
    check("win line is recorded", g.winX1 == 5 && g.winX2 == 9 &&
                                      g.winY1 == 7 && g.winY2 == 7);
    check("moves are rejected after the win", !gamePlaceStone(&g, 0, 7));

    /* Vertical five. */
    gameInit(&g, 2);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    for (int i = 0; i < 5; ++i) {
        gamePlaceStone(&g, 3, 3 + i);
        if (i < 4) gamePlaceStone(&g, 12, i);
    }
    check("vertical five wins", g.winner == CELL_BLACK);
    check("vertical win line is recorded", g.winY1 == 3 && g.winY2 == 7);

    /* Diagonal five. */
    gameInit(&g, 3);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    for (int i = 0; i < 5; ++i) {
        gamePlaceStone(&g, 2 + i, 2 + i);
        if (i < 4) gamePlaceStone(&g, 12, 12 - i);
    }
    check("diagonal five wins", g.winner == CELL_BLACK);

    /* Anti-diagonal five. */
    gameInit(&g, 4);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    for (int i = 0; i < 5; ++i) {
        gamePlaceStone(&g, 10 - i, 2 + i);
        if (i < 4) gamePlaceStone(&g, 0, 12 - i);
    }
    check("anti-diagonal five wins", g.winner == CELL_BLACK);

    /* Four in a row is not a win. */
    gameInit(&g, 5);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    for (int i = 0; i < 4; ++i) {
        gamePlaceStone(&g, 4 + i, 9);
        gamePlaceStone(&g, 4 + i, 3);
    }
    check("four in a row does not win", g.winner == 0 && g.phase == PHASE_PLAY);

    /* Occupied cells are refused. */
    gameInit(&g, 6);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    check("first stone is placed", gamePlaceStone(&g, 7, 7));
    check("same cell is refused", !gamePlaceStone(&g, 7, 7));
    check("refusal plays an error sound", g.sfx == SFX_BAD);

    /* Cursor clamps to the board. */
    gameInit(&g, 7);
    gameMoveCursor(&g, -99, -99);
    check("cursor clamps at A1", g.cursorX == 0 && g.cursorY == 0);
    gameMoveCursor(&g, 99, 99);
    check("cursor clamps at O15", g.cursorX == BOARD_N - 1 && g.cursorY == BOARD_N - 1);

    /* Match start follows the menu. */
    gameInit(&g, 8);
    g.menuIndex = 1;
    gameStartMatch(&g);
    check("versus match starts from the menu", g.mode == MODE_VERSUS);
    check("versus match clears the board", g.moveCount == 0 && g.phase == PHASE_PLAY);
    gamePlaceStone(&g, 7, 7);
    check("versus mode hands the turn to white", g.turn == CELL_WHITE);
    check("versus mode never schedules the AI", g.aiDelay == 0);

    /* Single player: AI reply, then undo both stones. */
    gameInit(&g, 9);
    gameStartMatch(&g);
    check("single match defaults to easier AI", g.mode == MODE_SINGLE);
    gamePlaceStone(&g, 7, 7);
    check("single mode schedules an AI reply", g.aiDelay > 0);
    gameUpdate(&g, 1200);
    check("AI replies after its delay", g.moveCount == 2 && g.turn == CELL_BLACK);
    check("AI reply lands on the board", g.board[g.lastY][g.lastX] == CELL_WHITE);
    gameUndo(&g);
    check("undo takes back both stones", g.moveCount == 0 && g.turn == CELL_BLACK);
    check("undo clears the winner", g.winner == 0);

    /* AI openings and threats. */
    gameInit(&g, 10);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    int opening = gameAiChooseMove(&g, DIFF_HARD);
    check("AI opens on the centre", opening == 7 * BOARD_N + 7);

    gameInit(&g, 11);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    g.board[7][3] = g.board[7][4] = g.board[7][5] = g.board[7][6] = CELL_WHITE;
    g.board[7][2] = CELL_BLACK;
    g.board[6][6] = g.board[8][8] = CELL_BLACK;
    g.turn = CELL_WHITE;
    int winningMove = gameAiChooseMove(&g, DIFF_NORMAL);
    check("AI completes its own five", winningMove == 7 * BOARD_N + 7);

    gameInit(&g, 12);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    g.board[9][3] = g.board[9][4] = g.board[9][5] = g.board[9][6] = CELL_BLACK;
    g.board[8][8] = g.board[10][10] = CELL_WHITE;
    g.turn = CELL_WHITE;
    int blockMove = gameAiChooseMove(&g, DIFF_NORMAL);
    check("AI blocks an open four", blockMove == 9 * BOARD_N + 2 ||
                                    blockMove == 9 * BOARD_N + 7);

    /* Hint helper must point at a legal move. */
    gameInit(&g, 13);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    g.board[7][7] = CELL_BLACK;
    g.turn = CELL_WHITE;
    gameRequestHint(&g);
    check("hint lands on an empty cell",
          g.hintX >= 0 && g.board[g.hintY][g.hintX] == CELL_EMPTY);

    /* AI self-play: every move legal, game keeps moving. */
    gameInit(&g, 14);
    g.mode = MODE_VERSUS;
    g.phase = PHASE_PLAY;
    bool legal = true;
    int played = 0;
    while (g.winner == 0 && played < 120) {
        int index = gameAiChooseMove(&g, DIFF_NORMAL);
        if (index < 0) break;
        int x = index % BOARD_N;
        int y = index / BOARD_N;
        if (g.board[y][x] != CELL_EMPTY) {
            legal = false;
            break;
        }
        if (!gamePlaceStone(&g, x, y)) {
            legal = false;
            break;
        }
        ++played;
    }
    check("AI only picks empty cells", legal);
    check("AI self-play reaches a result", g.winner != 0 || played == 120);

    /* Button wiring: menu -> match -> place -> pause -> restart. */
    {
        App app;
        std::memset(&app, 0, sizeof(app));
        app.running = 1;
        gameInit(&app.game, 15);

        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        handleEvent(&app, &e);
        check("A starts a match from the menu", app.game.phase == PHASE_PLAY);

        app.game.cursorX = 7;
        app.game.cursorY = 7;
        handleEvent(&app, &e);
        check("A places the cursor stone", app.game.moveCount == 1);
        check("the placed stone belongs to black",
              app.game.board[7][7] == CELL_BLACK);

        e.cbutton.button = SDL_CONTROLLER_BUTTON_B;
        handleEvent(&app, &e);
        check("B takes back the stone", app.game.moveCount == 0);
        check("undo hands the turn back to black", app.game.turn == CELL_BLACK);

        e.cbutton.button = SDL_CONTROLLER_BUTTON_X;
        handleEvent(&app, &e);
        check("X asks for a hint", app.game.hintTimer > 0);
        check("hint points at the centre opening",
              app.game.hintX == 7 && app.game.hintY == 7);

        e.cbutton.button = SDL_CONTROLLER_BUTTON_START;
        handleEvent(&app, &e);
        check("START opens the pause menu", app.game.phase == PHASE_PAUSE);
        applyPauseStep(&app.game, 2);
        check("pause menu moves down", app.game.pauseIndex == PAUSE_RESTART);
        app.game.cursorX = 5;
        app.game.cursorY = 5;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        handleEvent(&app, &e);
        check("A on restart clears the board",
              app.game.phase == PHASE_PLAY && app.game.moveCount == 0);
        check("restart puts the cursor back on the centre",
              app.game.cursorX == 7 && app.game.cursorY == 7);

        e.cbutton.button = SDL_CONTROLLER_BUTTON_START;
        handleEvent(&app, &e);
        app.game.pauseIndex = PAUSE_MENU;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        handleEvent(&app, &e);
        check("pause menu can return to the title", app.game.phase == PHASE_MENU);

        e.cbutton.button = SDL_CONTROLLER_BUTTON_B;
        handleEvent(&app, &e);
        check("B leaves the game from the title", app.running == 0);
    }

    /* Game over: A rematches, B goes back to the title. */
    {
        App app;
        std::memset(&app, 0, sizeof(app));
        app.running = 1;
        gameInit(&app.game, 16);
        app.game.mode = MODE_VERSUS;
        app.game.phase = PHASE_PLAY;
        for (int i = 0; i < 5; ++i) {
            gamePlaceStone(&app.game, 4 + i, 6);
            if (i < 4) gamePlaceStone(&app.game, 4 + i, 9);
        }
        check("scripted game reaches game over", app.game.phase == PHASE_OVER);

        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        handleEvent(&app, &e);
        check("A rematches after game over",
              app.game.phase == PHASE_PLAY && app.game.moveCount == 0);

        for (int i = 0; i < 5; ++i) {
            gamePlaceStone(&app.game, 4 + i, 6);
            if (i < 4) gamePlaceStone(&app.game, 4 + i, 9);
        }
        e.cbutton.button = SDL_CONTROLLER_BUTTON_B;
        handleEvent(&app, &e);
        check("B leaves game over for the title", app.game.phase == PHASE_MENU);
    }

    /* In single player the board refuses input while the AI is on move. */
    {
        App app;
        std::memset(&app, 0, sizeof(app));
        app.running = 1;
        gameInit(&app.game, 17);
        gameStartMatch(&app.game);
        gamePlaceStone(&app.game, 7, 7);
        app.game.cursorX = 0;
        app.game.cursorY = 0;
        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        handleEvent(&app, &e);
        check("A is ignored while the AI thinks",
              app.game.moveCount == 1 && app.game.sfx == SFX_BAD);
    }

    std::printf("self-test: %d/%d PASS\n", gPass, gTotal);
}

} // namespace

int main(int argc, char **argv)
{
    const char *snapshot = NULL;
    const char *screen = "menu";
    unsigned seed = 0;
    bool gpuSnapshot = false;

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
        } else if (std::strcmp(argv[i], "--gpu") == 0) {
            gpuSnapshot = true;
        }
    }

    if (snapshot) return runSnapshot(snapshot, screen, seed, gpuSnapshot);
    return runGame(seed);
}
