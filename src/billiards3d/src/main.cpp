#include "audio.h"
#include "billiards.h"
#include "input.h"
#include "renderer.h"

#include <SDL.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
const double FIXED_STEP = 1.0 / 240.0;
/* Small step for the D-pad so the aim can be nudged without the right stick. */
const double AIM_STEP = 0.006;
const double POWER_RATE = 0.85;
const double AIM_STICK_RATE = 1.8;
const double STRIKE_STICK_RATE = 1.2;

double clampValue(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

double stickValue(Sint16 raw)
{
    double v = raw / 32768.0;
    return (v > -0.18 && v < 0.18) ? 0.0 : v;
}

/* Analogue triggers rest at -32767 on some pads and 0 on others. */
double triggerValue(Sint16 raw)
{
    if (raw <= 0) return 0.0;
    double v = raw / 32767.0;
    return v < 0.25 ? 0.0 : v;
}

double testYaw = 0.0;
double testZoom = 1.0;
double testCueX = 0.0;
double testCueY = 0.0;
bool testFocus = false;
bool testNumbers = false;
int testTable = TABLE_US;
int testTutStep = 0;

struct App {
    Game game;
    InputState *input;
    int running;
    unsigned seed;
    int menuRepeatAcc;
    /* 0/1 left stick, 2/3 right stick, 4/5 L2/R2 triggers. */
    Sint16 axes[6];
    int powerUpHeld;
    int powerDownHeld;
};

void onAction(InputAction action, void *user)
{
    App *app = (App *)user;
    Game *g = &app->game;
    if (action == ACT_QUIT) {
        app->running = 0;
        return;
    }
    if (action == ACT_PAUSE) {
        if (g->phase == PHASE_AIM || g->phase == PHASE_ROLL) {
            g->paused = !g->paused;
            g->pauseIndex = 0;
        }
        return;
    }
    if (g->paused) {
        if (action == ACT_MENU_UP || action == ACT_MENU_DOWN) {
            g->pauseIndex = (g->pauseIndex + 1) % 2;
        } else if (action == ACT_CONFIRM) {
            if (g->pauseIndex == 1) app->running = 0;
            else g->paused = false;
        } else if (action == ACT_TOGGLE_GUIDE || action == ACT_MENU_RETURN) {
            g->paused = false;
        }
        return;
    }
    if (action == ACT_TOGGLE_GUIDE) {
        if (g->tutorial) {
            gameTutorialExit(g);
        } else {
            g->guideOn = !g->guideOn;
        }
        return;
    }
    if (action == ACT_TOGGLE_VIEW) {
        g->topView = !g->topView;
        return;
    }
    if (action == ACT_TOGGLE_FOCUS) {
        g->focusView = !g->focusView;
        return;
    }
    if (action == ACT_TOGGLE_NUMBERS) {
        g->numberView = !g->numberView;
        return;
    }
    if (action == ACT_MENU_RETURN) {
        if (g->phase == PHASE_OVER) {
            g->phase = PHASE_MENU;
            g->messageTime = 0.0;
        }
        return;
    }
    if (action == ACT_MENU_UP || action == ACT_MENU_DOWN) {
        if (g->phase == PHASE_MENU) g->menuIndex = (g->menuIndex + 1) % 3;
        return;
    }
    if (action == ACT_CONFIRM) {
        if (g->phase == PHASE_MENU) {
            if (g->menuIndex == 2) {
                gameStartTutorial(g, g->tableType);
            } else {
                gameInitWithTable(g, g->menuIndex == 0 ? MODE_CPU : MODE_VERSUS,
                                  app->seed, g->tableType);
                g->phase = PHASE_AIM;
            }
        } else if (g->phase == PHASE_OVER) {
            gameInitWithTable(g, g->mode,
                              app->seed ? app->seed : (unsigned)SDL_GetTicks(),
                              g->tableType);
            g->phase = PHASE_AIM;
        }
        return;
    }
    switch (action) {
    case ACT_AIM_LEFT:
        if (g->phase == PHASE_MENU) {
            gameSetTableType(g, (g->tableType + TABLE_TYPE_COUNT - 1) %
                                    TABLE_TYPE_COUNT);
        } else if (g->phase == PHASE_AIM) {
            gameAimBy(g, -AIM_STEP);
        }
        break;
    case ACT_AIM_RIGHT:
        if (g->phase == PHASE_MENU) {
            gameSetTableType(g, (g->tableType + 1) % TABLE_TYPE_COUNT);
        } else if (g->phase == PHASE_AIM) {
            gameAimBy(g, AIM_STEP);
        }
        break;
    case ACT_SHOOT:
        if (g->tutorial) {
            gameTutorialAdvance(g);
        } else if (g->phase == PHASE_AIM) {
            gameShoot(g);
        }
        break;
    default:
        break;
    }
}

int handleEvent(App *app, const SDL_Event *e)
{
    Game *g = &app->game;
    if (e->type == SDL_QUIT) return 0;
    if (e->type == SDL_CONTROLLERAXISMOTION) {
        int axis = e->caxis.axis;
        if (axis >= 0 && axis < 6) app->axes[axis] = e->caxis.value;
        return 1;
    }
    if (e->type == SDL_KEYDOWN || e->type == SDL_KEYUP) {
        int down = (e->type == SDL_KEYDOWN);
        int repeat = down ? e->key.repeat : 0;
        SDL_Keycode key = e->key.keysym.sym;
        switch (key) {
        case SDLK_LEFT:
        case SDLK_a:
            inputSet(app->input, 0, down);
            break;
        case SDLK_RIGHT:
        case SDLK_d:
            inputSet(app->input, 1, down);
            break;
        case SDLK_UP:
        case SDLK_w:
            inputSet(app->input, 2, down);
            if (down && !repeat && (g->phase == PHASE_MENU || g->paused)) onAction(ACT_MENU_UP, app);
            break;
        case SDLK_DOWN:
        case SDLK_s:
            inputSet(app->input, 3, down);
            if (down && !repeat && (g->phase == PHASE_MENU || g->paused)) onAction(ACT_MENU_DOWN, app);
            break;
        case SDLK_SPACE:
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (g->phase == PHASE_ROLL && !g->paused) g->fastForward = down;
            else if (down && !repeat) {
                onAction(g->phase == PHASE_MENU || g->phase == PHASE_OVER || g->paused
                             ? ACT_CONFIRM : ACT_SHOOT, app);
            }
            break;
        case SDLK_x:
            if (down && !repeat) onAction(ACT_TOGGLE_NUMBERS, app);
            break;
        case SDLK_q:
            app->powerDownHeld = down;
            break;
        case SDLK_e:
            app->powerUpHeld = down;
            break;
        case SDLK_b:
            if (down && !repeat) {
                onAction(g->phase == PHASE_OVER ? ACT_MENU_RETURN : ACT_TOGGLE_GUIDE, app);
            }
            break;
        case SDLK_v:
            if (down && !repeat) onAction(ACT_TOGGLE_VIEW, app);
            break;
        case SDLK_f:
            if (down && !repeat) onAction(ACT_TOGGLE_FOCUS, app);
            break;
        case SDLK_ESCAPE:
        case SDLK_p:
            if (down && !repeat) onAction(ACT_PAUSE, app);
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
        int button = e->cbutton.button;
        switch (button) {
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
            inputSet(app->input, 0, down);
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
            inputSet(app->input, 1, down);
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:
            inputSet(app->input, 2, down);
            if (down && (g->phase == PHASE_MENU || g->paused)) onAction(ACT_MENU_UP, app);
            break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
            inputSet(app->input, 3, down);
            if (down && (g->phase == PHASE_MENU || g->paused)) onAction(ACT_MENU_DOWN, app);
            break;
        case SDL_CONTROLLER_BUTTON_A:
            if (g->phase == PHASE_ROLL && !g->paused) g->fastForward = down;
            else if (down) {
                onAction(g->phase == PHASE_MENU || g->phase == PHASE_OVER || g->paused
                             ? ACT_CONFIRM : ACT_SHOOT, app);
            }
            break;
        case SDL_CONTROLLER_BUTTON_X:
            if (down) onAction(ACT_TOGGLE_NUMBERS, app);
            break;
        case SDL_CONTROLLER_BUTTON_B:
            if (down) {
                onAction(g->phase == PHASE_OVER ? ACT_MENU_RETURN : ACT_TOGGLE_GUIDE, app);
            }
            break;
        case SDL_CONTROLLER_BUTTON_Y:
        case SDL_CONTROLLER_BUTTON_BACK:
            if (down) onAction(ACT_TOGGLE_VIEW, app);
            break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
            app->powerDownHeld = down;
            break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
            app->powerUpHeld = down;
            break;
        case SDL_CONTROLLER_BUTTON_RIGHTSTICK:
            if (down) onAction(ACT_TOGGLE_FOCUS, app);
            break;
        case SDL_CONTROLLER_BUTTON_START:
            if (down) onAction(ACT_PAUSE, app);
            break;
        default:
            break;
        }
        return 1;
    }
    return 1;
}

/* Right stick steers the shot. Outside focus mode the horizontal deflection
   rotates the aim and the angle stays once the stick returns to center. Inside
   focus mode it becomes fine tuning for the strike point on the cue ball. */
void applyStickInput(App *app, int dtMs)
{
    Game *g = &app->game;
    double rx = stickValue(app->axes[2]);
    double ry = stickValue(app->axes[3]);
    double dt = dtMs * 0.001;
    if (g->phase != PHASE_AIM || g->paused) return;

    if (g->focusView) {
        gameSetCueOffset(g, g->cueOffsetX + rx * STRIKE_STICK_RATE * dt,
                            g->cueOffsetY + ry * STRIKE_STICK_RATE * dt);
        return;
    }
    gameAimBy(g, rx * AIM_STICK_RATE * dt);
}

/* Power lives on the rear shoulders: L1/L2 lowers it, R1/R2 raises it. Holding
   the button ramps the value continuously, so it doubles as a fine control. */
void applyPowerInput(App *app, int dtMs)
{
    Game *g = &app->game;
    if (g->phase != PHASE_AIM || g->paused) return;
    double down = app->powerDownHeld ? 1.0 : triggerValue(app->axes[4]);
    double up = app->powerUpHeld ? 1.0 : triggerValue(app->axes[5]);
    double delta = up - down;
    if (delta == 0.0) return;
    gamePowerBy(g, delta * POWER_RATE * dtMs * 0.001);
}

int runGame(unsigned seed, GameMode mode)
{
    App app;
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_GameController *pad = NULL;
    Uint64 prev, now;
    double accumulator = 0.0;
    int i;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) < 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    Uint32 flags = SDL_WINDOW_SHOWN;
    if (std::getenv("R36S_FULLSCREEN")) flags |= SDL_WINDOW_FULLSCREEN;
    window = SDL_CreateWindow("3D Billiards", SDL_WINDOWPOS_CENTERED,
                              SDL_WINDOWPOS_CENTERED, VIEW_W, VIEW_H, flags);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);

    for (i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad) break;
        }
    }

    std::memset(&app, 0, sizeof(app));
    app.seed = seed;
    app.input = inputCreate();
    app.running = 1;
    gameInit(&app.game, mode, seed);
    if (mode == MODE_CPU) {
        app.game.phase = PHASE_MENU;
        app.game.menuIndex = 0;
    }
    audioInit();

    prev = SDL_GetTicks64();
    while (app.running) {
        SDL_Event e;
        int dtMs;
        while (SDL_PollEvent(&e)) {
            if (!handleEvent(&app, &e)) app.running = 0;
        }
        if (!app.running) break;
        now = SDL_GetTicks64();
        dtMs = (int)(now - prev);
        prev = now;
        if (dtMs < 0) dtMs = 0;
        if (dtMs > 100) dtMs = 100;

        inputUpdate(app.input, dtMs, onAction, &app);

        double lx = stickValue(app.axes[0]);
        double ly = stickValue(app.axes[1]);
        app.game.viewYaw = clampValue(app.game.viewYaw + lx * 0.0018 * dtMs,
                                      -1.2, 1.2);
        app.game.zoom = clampValue(app.game.zoom - ly * 0.0012 * dtMs,
                                   0.75, 1.5);
        applyStickInput(&app, dtMs);
        applyPowerInput(&app, dtMs);

        if (app.game.phase == PHASE_MENU) {
            int dir = inputHeld(app.input, 2) ? -1 :
                      (inputHeld(app.input, 3) ? 1 : 0);
            if (dir == 0) {
                app.menuRepeatAcc = 0;
            } else {
                app.menuRepeatAcc += dtMs;
                if (app.menuRepeatAcc >= 260) {
                    app.menuRepeatAcc = 170;
                    onAction(dir < 0 ? ACT_MENU_UP : ACT_MENU_DOWN, &app);
                }
            }
        }

        if (app.game.phase == PHASE_ROLL && !app.game.paused) {
            accumulator += dtMs / 1000.0 * (app.game.fastForward ? 4.0 : 1.0);
            int steps = 0;
            while (accumulator >= FIXED_STEP && steps < 48) {
                gameStep(&app.game, FIXED_STEP);
                accumulator -= FIXED_STEP;
                ++steps;
                if (app.game.phase != PHASE_ROLL) break;
            }
            if (steps >= 48) accumulator = 0.0;
        } else {
            accumulator = 0.0;
            gameStep(&app.game, dtMs / 1000.0);
        }

        if (app.game.sfx != 0) {
            audioPlay(app.game.sfx);
            app.game.sfx = 0;
        }

        renderFrame(renderer, &app.game);
        SDL_Delay(12);
    }

    audioShutdown();
    inputDestroy(app.input);
    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

int runSnapshot(const char *path, unsigned seed, const char *screen)
{
    SDL_Window *window;
    SDL_Renderer *renderer;
    Game game;
    int ok;

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    window = SDL_CreateWindow("snapshot", SDL_WINDOWPOS_CENTERED,
                              SDL_WINDOWPOS_CENTERED, VIEW_W, VIEW_H, SDL_WINDOW_HIDDEN);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);

    gameInitWithTable(&game, MODE_CPU, seed, testTable);
    game.viewYaw = testYaw;
    game.zoom = testZoom;
    game.cueOffsetX = testCueX;
    game.cueOffsetY = testCueY;
    game.focusView = testFocus;
    game.numberView = testNumbers;
    if (screen && std::strcmp(screen, "break") == 0) {
        game.aim = 0.0;
        game.power = 1.0;
        game.messageTime = 0.0;
        gameShoot(&game);
        for (int i = 0; i < 120; ++i) gameStep(&game, 1.0 / 240.0);
    } else {
        game.balls[0].p = Vec2{-0.52, -0.10};
        game.aim = 0.035;
        game.power = 0.72;
        game.balls[11].pocketed = true;
        game.balls[14].pocketed = true;
        gameSetMessage(&game, "GOOD SHOT - SAME TURN", 5.0);
    }

    if (screen && std::strcmp(screen, "tutorial") == 0) {
        gameStartTutorial(&game, testTable);
        for (int s = 0; s < testTutStep; ++s) gameTutorialAdvance(&game);
    } else if (screen && std::strcmp(screen, "strike") == 0) {
        game.phase = PHASE_ROLL;
        game.strikeTime = 0.06;
        game.strikeCue = game.balls[0].p;
        game.strikeAim = game.aim;
        game.strikePower = game.power;
        game.balls[0].p.x += 0.04;
    } else if (screen && std::strcmp(screen, "top") == 0) {
        game.phase = PHASE_AIM;
        game.topView = true;
    } else if (screen && std::strcmp(screen, "menu") == 0) {
        game.phase = PHASE_MENU;
        game.menuIndex = 0;
        game.messageTime = 0.0;
    } else if (screen && std::strcmp(screen, "pause") == 0) {
        game.phase = PHASE_AIM;
        game.paused = true;
    } else if (screen && std::strcmp(screen, "over") == 0) {
        game.phase = PHASE_OVER;
        game.winner = 0;
        gameSetMessage(&game, "YOU WIN!", 5.0);
    } else {
        game.phase = PHASE_AIM;
    }
    renderFrame(renderer, &game);
    ok = renderSaveBmp(renderer, path);
    if (!ok) std::fprintf(stderr, "renderSaveBmp failed for %s\n", path);

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return ok ? 0 : 1;
}

int gTotal = 0;
int gPass = 0;

void check(const char *name, int condition)
{
    ++gTotal;
    if (condition) ++gPass;
    else std::fprintf(stderr, "FAIL: %s\n", name);
}

bool simulateGame(unsigned seed, int maxShots, int *shotsOut,
                  int *winnerOut, int *pottedOut)
{
    Game g;
    gameInit(&g, MODE_VERSUS, seed);
    int shots = 0;
    long steps = 0;
    while (g.phase != PHASE_OVER && shots < maxShots && steps < 2000000) {
        if (g.phase == PHASE_AIM) {
            gameAutoShot(&g);
            ++shots;
        } else if (g.phase == PHASE_ROLL) {
            gameStep(&g, 1.0 / 240.0);
            ++steps;
        } else {
            break;
        }
    }
    int pocketed = 0;
    for (int i = 1; i <= 15; ++i) pocketed += g.balls[i].pocketed ? 1 : 0;
    if (shotsOut) *shotsOut = shots;
    if (winnerOut) *winnerOut = g.winner;
    if (pottedOut) *pottedOut = pocketed;
    return g.phase == PHASE_OVER && g.winner >= 0;
}

int runGameTest(unsigned seed)
{
    int shots = 0, winner = -1, pocketed = 0;
    bool ok = simulateGame(seed, 400, &shots, &winner, &pocketed);
    std::printf("game-test seed=%u finished=%s shots=%d potted=%d winner=%d\n",
                seed, ok ? "yes" : "NO", shots, pocketed, winner);
    return ok ? 0 : 1;
}

int runBreakTest(void)
{
    const double powers[4] = {0.25, 0.5, 0.75, 1.0};
    for (int p = 0; p < 4; ++p) {
        Game g;
        gameInit(&g, MODE_VERSUS, 12345);
        Vec2 origin[BALL_COUNT];
        for (int i = 0; i < BALL_COUNT; ++i) origin[i] = g.balls[i].p;
        g.aim = 0.0;
        g.power = powers[p];
        gameShoot(&g);
        double launchSpeed = std::sqrt(g.balls[0].v.x * g.balls[0].v.x +
                                       g.balls[0].v.y * g.balls[0].v.y);
        double impactSpeed = 0.0;
        int movingAfter = 0;
        double maxSpread = 0.0;
        int pocketed = 0;
        bool impacted = false;
        int impactStep = -1;
        for (int step = 0; step < 1600; ++step) {
            double cueBefore = std::sqrt(g.balls[0].v.x * g.balls[0].v.x +
                                         g.balls[0].v.y * g.balls[0].v.y);
            gameStep(&g, 1.0 / 240.0);
            if (!impacted) {
                for (int i = 1; i < BALL_COUNT; ++i) {
                    double s = std::sqrt(g.balls[i].v.x * g.balls[i].v.x +
                                         g.balls[i].v.y * g.balls[i].v.y);
                    if (s > 0.15) {
                        impacted = true;
                        impactStep = step;
                        impactSpeed = cueBefore;
                        break;
                    }
                }
            }
            if (impacted && step == impactStep + 120) {
                for (int i = 1; i < BALL_COUNT; ++i) {
                    double s = std::sqrt(g.balls[i].v.x * g.balls[i].v.x +
                                         g.balls[i].v.y * g.balls[i].v.y);
                    if (s > 0.3) ++movingAfter;
                    if (!g.balls[i].pocketed) {
                        double dx = g.balls[i].p.x - origin[i].x;
                        double dy = g.balls[i].p.y - origin[i].y;
                        double d = std::sqrt(dx * dx + dy * dy);
                        if (d > maxSpread) maxSpread = d;
                    }
                }
            }
        }
        for (int i = 1; i <= 15; ++i) pocketed += g.balls[i].pocketed ? 1 : 0;
        std::printf("break power=%.2f launch=%.2f impact=%.2f moving=%d spread=%.2f potted=%d\n",
                    powers[p], launchSpeed, impactSpeed, movingAfter, maxSpread, pocketed);
    }
    return 0;
}

void runSelfTest(void)
{
    Game g;
    gameInit(&g, MODE_CPU, 12345);

    check("rack has 16 balls", g.balls[15].num == 15 && !g.balls[15].pocketed);
    check("cue starts behind the head string",
          g.balls[0].p.x <= -TABLE_LEN * 0.25 + 1e-9);
    bool rackClear = true;
    for (int i = 1; i < BALL_COUNT; ++i) {
        if (g.balls[i].pocketed) continue;
        for (int j = i + 1; j < BALL_COUNT; ++j) {
            if (g.balls[j].pocketed) continue;
            double dx = g.balls[i].p.x - g.balls[j].p.x;
            double dy = g.balls[i].p.y - g.balls[j].p.y;
            if (std::sqrt(dx * dx + dy * dy) < 2.0 * BALL_RADIUS * 0.97) rackClear = false;
        }
    }
    check("rack balls do not overlap", rackClear);
    check("initial groups are seven each",
          gameGroupRemaining(&g, 0) == 7 && gameGroupRemaining(&g, 1) == 7);
    check("solids are not a stripe target", !gameIsTarget(&g, 1, 3));
    check("eight ball is locked before clearance", !gameIsTarget(&g, 0, 8));
    g.groupCleared[0] = true;
    check("eight ball unlocks after clearance", gameIsTarget(&g, 0, 8));
    g.groupCleared[0] = false;

    Vec2 contact, ghost, targetDir;
    int targetNum = 0;
    bool ballHit = false;
    gameComputeAim(&g, &contact, &ghost, &targetDir, &targetNum, &ballHit);
    check("aim guide finds the apex ball", ballHit && targetNum == 1);

    gamePowerBy(&g, 10.0);
    check("power clamps to 100 percent", g.power == 1.0);
    gamePowerBy(&g, -10.0);
    check("power clamps to minimum", g.power == 0.08);
    gameAimBy(&g, 2.0 * 3.14159265358979323846 + 0.1);
    check("aim wraps once around the circle", std::fabs(g.aim - 0.1) < 1e-6);

    gameInit(&g, MODE_VERSUS, 777);
    g.aim = 0.0;
    g.power = 0.4;
    gameShoot(&g);
    double startX = g.balls[0].p.x;
    for (int i = 0; i < 60; ++i) gameStep(&g, 1.0 / 120.0);
    check("cue ball moves forward after a shot", g.balls[0].p.x > startX + 0.05);
    check("shot enters rolling phase", g.phase == PHASE_ROLL);

    gameInit(&g, MODE_VERSUS, 778);
    g.phase = PHASE_ROLL;
    g.balls[0].p = Vec2{0.0, 0.0};
    g.balls[0].v = Vec2{1.0, 0.0};
    g.balls[1].p = Vec2{0.10, 0.0};
    g.balls[1].v = Vec2{0.0, 0.0};
    for (int i = 2; i < BALL_COUNT; ++i) g.balls[i].pocketed = true;
    for (int i = 0; i < 16; ++i) gameStep(&g, 1.0 / 120.0);
    check("ball-to-ball impact transfers momentum", g.balls[1].v.x > 0.3);
    check("first hit is recorded", g.shotFirstHit == 1);

    gameInit(&g, MODE_VERSUS, 779);
    g.phase = PHASE_ROLL;
    g.balls[1].p = Vec2{0.0, -TABLE_WIDTH * 0.5 + 0.01};
    g.balls[1].v = Vec2{0.0, -1.0};
    g.balls[2].p = Vec2{-0.3, 0.0};
    g.balls[2].v = Vec2{0.2, 0.0};
    gameStep(&g, 1.0 / 120.0);
    check("ball drops into a pocket", g.balls[1].pocketed);
    check("potted ball is logged for the shot", g.shotPocketCount == 1);

    gameInit(&g, MODE_VERSUS, 780);
    g.phase = PHASE_ROLL;
    g.balls[0].p = Vec2{0.0, TABLE_WIDTH * 0.5 - 0.01};
    g.balls[0].v = Vec2{0.0, 1.0};
    g.balls[2].p = Vec2{-0.3, 0.0};
    g.balls[2].v = Vec2{0.2, 0.0};
    gameStep(&g, 1.0 / 120.0);
    check("scratch is detected", g.shotScratch);

    {
        Game g2;
        gameInit(&g2, MODE_VERSUS, 4242);
        int offIndex = -1;
        for (int i = 1; i < BALL_COUNT; ++i) {
            if (g2.balls[i].num != i) {
                offIndex = i;
                break;
            }
        }
        check("rack slot differs from ball number", offIndex > 0);
        if (offIndex > 0) {
            for (int i = 1; i < BALL_COUNT; ++i) {
                if (i != offIndex) g2.balls[i].pocketed = true;
            }
            g2.balls[0].p = Vec2{g2.balls[offIndex].p.x - 0.60, g2.balls[offIndex].p.y};
            g2.aim = 0.0;
            g2.cueOffsetX = 0.0;
            g2.cueOffsetY = 0.0;
            Vec2 contact2, ghost2, dir2;
            int num = 0;
            bool hit = false;
            gameComputeAim(&g2, &contact2, &ghost2, &dir2, &num, &hit);
            check("aim guide reports the hit ball number",
                  hit && num == g2.balls[offIndex].num);
            check("hit ball number maps back to its rack slot",
                  gameBallIndexByNumber(&g2, num) == offIndex);
        }
    }

    {
        App app;
        std::memset(&app, 0, sizeof(app));
        app.input = inputCreate();
        app.running = 1;
        gameInit(&app.game, MODE_CPU, 4243);
        app.game.phase = PHASE_AIM;
        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.state = SDL_PRESSED;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_BACK;
        handleEvent(&app, &e);
        check("select toggles the 3D/2D view", app.game.topView);
        e.cbutton.button = SDL_CONTROLLER_BUTTON_Y;
        handleEvent(&app, &e);
        check("Y toggles the 3D/2D view", !app.game.topView);

        e.cbutton.button = SDL_CONTROLLER_BUTTON_X;
        handleEvent(&app, &e);
        check("X toggles the number-only view", app.game.numberView);
        check("X no longer shoots the cue ball", app.game.phase == PHASE_AIM);
        e.type = SDL_CONTROLLERBUTTONUP;
        e.cbutton.state = SDL_RELEASED;
        handleEvent(&app, &e);
        check("releasing X keeps the number view", app.game.numberView);
        inputDestroy(app.input);
    }

    {
        Game gz;
        gameInit(&gz, MODE_CPU, 4244);
        check("camera zoom starts at 1.0", gz.zoom == 1.0);
    }

    {
        App app;
        std::memset(&app, 0, sizeof(app));
        app.input = inputCreate();
        app.running = 1;
        gameInit(&app.game, MODE_CPU, 4245);
        app.game.phase = PHASE_AIM;
        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.state = SDL_PRESSED;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_START;
        handleEvent(&app, &e);
        check("start opens the pause menu",
              app.game.paused && app.game.pauseIndex == 0);
        e.cbutton.button = SDL_CONTROLLER_BUTTON_DPAD_DOWN;
        handleEvent(&app, &e);
        check("dpad down selects quit", app.game.pauseIndex == 1);
        e.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        handleEvent(&app, &e);
        check("A on quit ends the session", app.running == 0);
        app.running = 1;
        app.game.paused = true;
        app.game.pauseIndex = 0;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_A;
        handleEvent(&app, &e);
        check("A on resume keeps playing", app.running == 1 && !app.game.paused);
        e.cbutton.button = SDL_CONTROLLER_BUTTON_START;
        handleEvent(&app, &e);
        e.cbutton.button = SDL_CONTROLLER_BUTTON_B;
        handleEvent(&app, &e);
        check("B closes the pause menu", !app.game.paused);
        inputDestroy(app.input);
    }

    {
        App app;
        std::memset(&app, 0, sizeof(app));
        app.input = inputCreate();
        app.running = 1;
        gameInit(&app.game, MODE_VERSUS, 4246);
        app.game.phase = PHASE_AIM;
        double baseAim = app.game.aim;
        app.axes[2] = 32767;
        applyStickInput(&app, 500);
        check("right stick turns the aim", app.game.aim > baseAim + 0.5);
        check("right stick no longer shifts the cue tip",
              app.game.cueOffsetX == 0.0 && app.game.cueOffsetY == 0.0);
        double heldAim = app.game.aim;
        app.axes[2] = 0;
        app.axes[3] = -32767;
        applyStickInput(&app, 500);
        check("releasing the stick keeps the aim", app.game.aim == heldAim);

        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.state = SDL_PRESSED;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_RIGHTSTICK;
        handleEvent(&app, &e);
        check("R3 enters focus mode", app.game.focusView);
        e.type = SDL_CONTROLLERBUTTONUP;
        e.cbutton.state = SDL_RELEASED;
        handleEvent(&app, &e);
        check("releasing R3 keeps focus mode", app.game.focusView);

        app.axes[2] = 32767;
        applyStickInput(&app, 400);
        app.axes[2] = 0;
        applyStickInput(&app, 400);
        check("focus stick moves the strike point, not the aim",
              app.game.focusView && app.game.cueOffsetX > 0.2 &&
              app.game.aim == heldAim);

        app.axes[2] = -32767;
        app.axes[3] = -32767;
        for (int i = 0; i < 60; ++i) applyStickInput(&app, 100);
        app.axes[2] = 0;
        app.axes[3] = 0;
        double offLen = std::sqrt(app.game.cueOffsetX * app.game.cueOffsetX +
                                  app.game.cueOffsetY * app.game.cueOffsetY);
        check("strike point stays inside the ball face", offLen <= 1.0001);

        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.state = SDL_PRESSED;
        handleEvent(&app, &e);
        check("R3 again leaves focus mode", !app.game.focusView);
        inputDestroy(app.input);
    }

    {
        Game g;
        gameInit(&g, MODE_VERSUS, 4248);
        g.phase = PHASE_AIM;
        g.focusView = true;
        gameShoot(&g);
        check("shooting leaves focus mode",
              !g.focusView && g.phase == PHASE_ROLL);
        check("shooting triggers the cue sound", g.sfx == 4);
    }

    {
        App app;
        std::memset(&app, 0, sizeof(app));
        app.input = inputCreate();
        app.running = 1;
        gameInit(&app.game, MODE_CPU, 4249);
        app.game.phase = PHASE_AIM;
        double a0 = app.game.aim;
        inputSet(app.input, 1, 1);
        inputUpdate(app.input, 300, onAction, &app);
        inputSet(app.input, 1, 0);
        check("dpad nudges the aim with a fine step",
              std::fabs(app.game.aim - a0 - 2.0 * AIM_STEP) < 1e-9 &&
              AIM_STEP <= 0.01);

        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.state = SDL_PRESSED;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
        handleEvent(&app, &e);
        double p0 = app.game.power;
        applyPowerInput(&app, 500);
        check("R1 ramps the power up", app.game.power > p0 + 0.2);
        e.type = SDL_CONTROLLERBUTTONUP;
        e.cbutton.state = SDL_RELEASED;
        handleEvent(&app, &e);
        double p1 = app.game.power;
        applyPowerInput(&app, 500);
        check("releasing R1 holds the power",
              std::fabs(app.game.power - p1) < 1e-9);

        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.state = SDL_PRESSED;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_LEFTSHOULDER;
        handleEvent(&app, &e);
        applyPowerInput(&app, 500);
        check("L1 ramps the power down", app.game.power < p1 - 0.2);
        inputDestroy(app.input);
    }

    {
        Game us, small, snooker;
        gameInitWithTable(&us, MODE_VERSUS, 4250, TABLE_US);
        gameInitWithTable(&small, MODE_VERSUS, 4250, TABLE_SMALL);
        gameInitWithTable(&snooker, MODE_VERSUS, 4250, TABLE_SNOOKER);
        check("small table is shorter than the US table",
              small.tableLen < us.tableLen && small.pocketRadius < us.pocketRadius);
        check("snooker table is longer than the US table",
              snooker.tableLen > us.tableLen);
        check("each table keeps its rack on the felt",
              std::fabs(small.balls[15].p.x) < small.tableLen / 2 &&
              std::fabs(snooker.balls[15].p.x) < snooker.tableLen / 2);
        Vec2 pocket;
        gamePocketPos(&small, 0, &pocket);
        check("pockets follow the table size",
              std::fabs(pocket.x + small.tableLen / 2) < 1e-9 &&
              std::fabs(pocket.y + small.tableWidth / 2) < 1e-9);
        check("snooker scene uses its own ball colours",
              snooker.balls[1].color != us.balls[1].color);

        App app;
        std::memset(&app, 0, sizeof(app));
        app.input = inputCreate();
        gameInit(&app.game, MODE_CPU, 4251);
        app.game.phase = PHASE_MENU;
        onAction(ACT_AIM_RIGHT, &app);
        check("menu switches the table to the right",
              app.game.tableType == TABLE_SMALL);
        onAction(ACT_AIM_RIGHT, &app);
        onAction(ACT_AIM_RIGHT, &app);
        check("menu table selection wraps around",
              app.game.tableType == TABLE_US);
        onAction(ACT_AIM_LEFT, &app);
        check("menu switches the table to the left",
              app.game.tableType == TABLE_SNOOKER);
        inputDestroy(app.input);
    }

    {
        Game nine;
        gameInitWithTable(&nine, MODE_CPU, 4260, TABLE_SMALL);
        check("small table plays 9-ball",
              nine.rules == RULES_9BALL && gameLowestBall(&nine) == 1);
        check("9-ball rack has nine balls",
              !nine.balls[9].pocketed && nine.balls[10].pocketed);

        nine.shotTargetNum = 9;
        nine.shotFirstHit = 9;
        nine.shotPocketed[0] = 9;
        nine.shotPocketCount = 1;
        nine.phase = PHASE_ROLL;
        gameStep(&nine, 1.0 / 60.0);
        check("pocketing the 9 wins the rack",
              nine.phase == PHASE_OVER && nine.winner == 0);

        Game sn;
        gameInitWithTable(&sn, MODE_CPU, 4261, TABLE_SNOOKER);
        check("snooker rack has 15 reds and 6 colours",
              sn.rules == RULES_SNOOKER && gameRedsRemaining(&sn) == 15 &&
              !sn.balls[21].pocketed && sn.balls[21].points == 7);
        check("snooker starts on a red", gameSnookerOnValue(&sn) == 0);
        sn.snookerColorNext = true;
        check("snooker asks for a colour after a red",
              gameSnookerOnValue(&sn) == -1);

        Game red;
        gameInitWithTable(&red, MODE_CPU, 4262, TABLE_SNOOKER);
        red.shotOnRed = true;
        red.shotFirstHit = 1;
        red.balls[1].pocketed = true;
        red.shotPocketed[0] = 1;
        red.shotPocketCount = 1;
        red.phase = PHASE_ROLL;
        gameStep(&red, 1.0 / 60.0);
        check("a red scores one point",
              red.score[0] == 1 && red.snookerColorNext);

        Game simNine, simSnooker;
        gameInitWithTable(&simNine, MODE_VERSUS, 4300, TABLE_SMALL);
        gameInitWithTable(&simSnooker, MODE_VERSUS, 4301, TABLE_SNOOKER);
        int nineShots = 0;
        long nineSteps = 0;
        while (simNine.phase != PHASE_OVER && nineShots < 40 && nineSteps < 200000) {
            if (simNine.phase == PHASE_AIM) {
                gameAutoShot(&simNine);
                ++nineShots;
            } else if (simNine.phase == PHASE_ROLL) {
                gameStep(&simNine, 1.0 / 240.0);
                ++nineSteps;
            } else {
                break;
            }
        }
        check("9-ball AI plays without stalling",
              simNine.phase == PHASE_OVER || nineShots == 40);

        int snookerShots = 0;
        long snookerSteps = 0;
        while (simSnooker.phase != PHASE_OVER && snookerShots < 40 &&
               snookerSteps < 200000) {
            if (simSnooker.phase == PHASE_AIM) {
                gameAutoShot(&simSnooker);
                ++snookerShots;
            } else if (simSnooker.phase == PHASE_ROLL) {
                gameStep(&simSnooker, 1.0 / 240.0);
                ++snookerSteps;
            } else {
                break;
            }
        }
        check("snooker AI plays without stalling",
              simSnooker.phase == PHASE_OVER || snookerShots == 40);
    }

    {
        Game g;
        gameStartTutorial(&g, TABLE_US);
        check("tutorial starts on step 1",
              g.tutorial && g.tutorialStep == 0 && g.phase == PHASE_AIM);
        {
            int guard = 0;
            while (g.phase == PHASE_AIM && guard++ < 300) {
                gameStep(&g, 1.0 / 60.0);
            }
            check("tutorial demo fires the cue by itself", g.phase == PHASE_ROLL);
            guard = 0;
            while (g.phase == PHASE_ROLL && guard++ < 900) {
                gameStep(&g, 1.0 / 60.0);
            }
            check("tutorial returns to aiming after the demo",
                  g.phase == PHASE_AIM && g.tutorial);
        }
        for (int i = 0; i < 7; ++i) gameTutorialAdvance(&g);
        check("tutorial advances through every step",
              g.tutorial && g.tutorialStep == 7);
        gameTutorialAdvance(&g);
        check("tutorial finishes back at the menu",
              !g.tutorial && g.phase == PHASE_MENU);

        App app;
        std::memset(&app, 0, sizeof(app));
        app.input = inputCreate();
        gameInit(&app.game, MODE_CPU, 4252);
        app.game.phase = PHASE_MENU;
        app.game.menuIndex = 2;
        onAction(ACT_CONFIRM, &app);
        check("menu starts the tutorial",
              app.game.tutorial && app.game.tutorialStep == 0);
        SDL_Event e;
        std::memset(&e, 0, sizeof(e));
        e.type = SDL_CONTROLLERBUTTONDOWN;
        e.cbutton.state = SDL_PRESSED;
        e.cbutton.button = SDL_CONTROLLER_BUTTON_B;
        handleEvent(&app, &e);
        check("B exits the tutorial to the menu",
              !app.game.tutorial && app.game.phase == PHASE_MENU);
        app.game.menuIndex = 0;
        onAction(ACT_MENU_UP, &app);
        onAction(ACT_MENU_UP, &app);
        onAction(ACT_MENU_UP, &app);
        check("menu has three entries and wraps", app.game.menuIndex == 0);
        inputDestroy(app.input);
    }

    {
        Game gHigh, gPlain;
        gameInit(&gHigh, MODE_VERSUS, 4247);
        gameInit(&gPlain, MODE_VERSUS, 4247);
        gHigh.power = 0.5;
        gPlain.power = 0.5;
        gameSetCueOffset(&gHigh, 0.0, -0.6);
        gameShoot(&gHigh);
        gameShoot(&gPlain);
        double highSpeed = std::sqrt(gHigh.balls[0].v.x * gHigh.balls[0].v.x +
                                     gHigh.balls[0].v.y * gHigh.balls[0].v.y);
        double plainSpeed = std::sqrt(gPlain.balls[0].v.x * gPlain.balls[0].v.x +
                                      gPlain.balls[0].v.y * gPlain.balls[0].v.y);
        check("high strike adds power", highSpeed > plainSpeed + 0.05);
    }

    {
        int shots = 0, winner = -1, pocketed = 0;
        bool finished = simulateGame(20261209u, 400, &shots, &winner, &pocketed);
        check("complete 8-ball game finishes", finished && winner >= 0);
        check("game ends with balls potted", pocketed >= 5);
        std::printf("game-test: shots=%d potted=%d winner=%d\n",
                    shots, pocketed, winner);
    }

    std::printf("self-test: %d/%d PASS\n", gPass, gTotal);
}

} // namespace

int main(int argc, char **argv)
{
    const char *snapshotPath = NULL;
    const char *screen = "play";
    unsigned seed = 0;
    GameMode mode = MODE_CPU;
    bool gameTest = false;
    bool breakTest = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-test") == 0) {
            runSelfTest();
            return gPass == gTotal ? 0 : 1;
        }
        if (std::strcmp(argv[i], "--game-test") == 0) {
            gameTest = true;
        } else if (std::strcmp(argv[i], "--break-test") == 0) {
            breakTest = true;
        }
        if (std::strcmp(argv[i], "--snapshot") == 0 && i + 1 < argc) {
            snapshotPath = argv[++i];
        } else if (std::strcmp(argv[i], "--screen") == 0 && i + 1 < argc) {
            screen = argv[++i];
        } else if (std::strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (unsigned)std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--yaw") == 0 && i + 1 < argc) {
            testYaw = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "--zoom") == 0 && i + 1 < argc) {
            testZoom = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "--cuex") == 0 && i + 1 < argc) {
            testCueX = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "--cuey") == 0 && i + 1 < argc) {
            testCueY = std::atof(argv[++i]);
        } else if (std::strcmp(argv[i], "--focus") == 0) {
            testFocus = true;
        } else if (std::strcmp(argv[i], "--numbers") == 0) {
            testNumbers = true;
        } else if (std::strcmp(argv[i], "--tutstep") == 0 && i + 1 < argc) {
            testTutStep = std::atoi(argv[++i]);
        } else if (std::strcmp(argv[i], "--table") == 0 && i + 1 < argc) {
            testTable = std::atoi(argv[++i]);
            if (testTable < 0 || testTable >= TABLE_TYPE_COUNT) testTable = TABLE_US;
        } else if (std::strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            mode = std::strcmp(argv[++i], "2p") == 0 ? MODE_VERSUS : MODE_CPU;
        }
    }
    if (gameTest) return runGameTest(seed ? seed : 20261209u);
    if (breakTest) return runBreakTest();
    if (snapshotPath) return runSnapshot(snapshotPath, seed ? seed : 4242u, screen);
    return runGame(seed, mode);
}
