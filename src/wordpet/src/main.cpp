#include "audio.h"
#include "game.h"
#include "renderer.h"
#include "wordbank.h"

#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

namespace {

struct App {
    Game game;
    SDL_GameController *pad;
    int running;
    std::vector<WordBank> banks;
    std::vector<BankChoice> choices;
    const WordBank *currentBank;
    int lastAudioSerial;
};

bool loadBanks(App *app, const std::vector<std::filesystem::path> &explicitPaths,
               const std::filesystem::path &directory)
{
    if (!app) return false;
    std::vector<std::filesystem::path> paths = explicitPaths;
    if (paths.empty()) paths = wordbankList(directory);
    if (paths.empty()) return false;

    app->banks.clear();
    for (const auto &path : paths) {
        WordBank bank;
        if (!wordbankLoad(path, bank)) {
            std::fprintf(stderr, "skipping invalid word bank: %s\n", path.u8string().c_str());
            continue;
        }
        app->banks.push_back(std::move(bank));
    }
    if (app->banks.empty()) return false;

    app->choices.clear();
    for (auto &bank : app->banks) {
        BankChoice choice{bank.name.c_str(), wordbankEntryCount(bank), &bank};
        app->choices.push_back(choice);
    }
    app->currentBank = &app->banks.front();
    app->game.bankIndex = 0;
    gameSetBank(&app->game, app->currentBank);
    return true;
}

void selectBank(App *app, int index)
{
    if (!app || index < 0 || index >= (int)app->banks.size()) return;
    app->game.bankIndex = index;
    app->currentBank = &app->banks[index];
    gameSetBank(&app->game, app->currentBank);
}

void playCurrentAudio(App *app)
{
    if (!app || !app->currentBank) return;
    int size = 0;
    const unsigned char *audio = wordbankAudio(*app->currentBank,
                                                app->game.questionWord, &size);
    if (audio && size > 0) audioPlayWav(audio, size);
}

void replayAudio(App *app)
{
    if (!app || app->game.menuOpen) return;
    if (app->game.phase != PHASE_QUIZ && app->game.phase != PHASE_FEEDBACK) return;
    if (app->game.mode != MODE_LISTEN) return;
    playCurrentAudio(app);
}

void updateAudio(App *app)
{
    if (!app) return;
    if (app->game.phase == PHASE_QUIZ && app->game.mode == MODE_LISTEN &&
        !app->game.menuOpen && app->game.audioSerial != app->lastAudioSerial) {
        app->lastAudioSerial = app->game.audioSerial;
        playCurrentAudio(app);
    }
}

void pressAnswer(App *app, int button)
{
    Game *g = &app->game;
    if (g->menuOpen) return;

    switch (g->phase) {
    case PHASE_TITLE:
        if (button == BTN_A) {
            g->phase = PHASE_MODE_SELECT;
            g->menuIndex = (int)g->mode;
        } else if (button == BTN_B) app->running = 0;
        return;
    case PHASE_MODE_SELECT:
        if (button == BTN_A) gameMenuSelect(g);
        else if (button == BTN_B) g->phase = PHASE_TITLE;
        return;
    case PHASE_BANK_SELECT:
        if (button == BTN_A) {
            selectBank(app, g->bankIndex);
            gameBankSelect(g, app->currentBank);
        } else if (button == BTN_B) {
            g->phase = PHASE_MODE_SELECT;
            g->menuIndex = (int)g->mode;
        }
        return;
    case PHASE_RESULT:
        if (button == BTN_A) {
            g->phase = PHASE_MODE_SELECT;
            g->menuIndex = (int)g->mode;
        } else if (button == BTN_B) {
            g->quitRequested = 1;
        }
        return;
    case PHASE_QUIZ:
    case PHASE_FEEDBACK:
    default:
        if (g->mode == MODE_FIND) {
            if (button == BTN_A) gameFindSelect(g);
            else if (button == BTN_B) gameFindCancel(g);
        } else {
            gameAnswer(g, button);
        }
        return;
    }
}

void moveSelection(App *app, int delta)
{
    Game *g = &app->game;
    if (g->menuOpen) gameMenuActionMove(g, delta);
    else if (g->phase == PHASE_BANK_SELECT) gameBankMove(g, delta, (int)app->banks.size());
    else if (g->phase == PHASE_MODE_SELECT) gameMenuMove(g, delta);
    else if (g->phase == PHASE_QUIZ && g->mode == MODE_FIND) gameFindMove(g, 0, delta);
}

void moveFindCursor(App *app, int dx, int dy)
{
    Game *g = &app->game;
    if (g->menuOpen || g->phase != PHASE_QUIZ || g->mode != MODE_FIND) return;
    gameFindMove(g, dx, dy);
}

void menuConfirm(App *app)
{
    if (!app->game.menuOpen) return;
    gameMenuActionConfirm(&app->game);
    if (app->game.quitRequested) app->running = 0;
}

void handleEvent(App *app, const SDL_Event *event)
{
    if (!app || !event) return;
    if (event->type == SDL_QUIT) {
        app->running = 0;
        return;
    }
    if (event->type == SDL_CONTROLLERDEVICEADDED && !app->pad) {
        if (SDL_IsGameController(event->cdevice.which)) {
            app->pad = SDL_GameControllerOpen(event->cdevice.which);
        }
        return;
    }
    if (event->type == SDL_CONTROLLERDEVICEREMOVED && app->pad) {
        SDL_GameController *removed = SDL_GameControllerFromInstanceID(event->cdevice.which);
        if (removed == app->pad) {
            SDL_GameControllerClose(app->pad);
            app->pad = nullptr;
        }
        return;
    }
    if (event->type == SDL_CONTROLLERBUTTONDOWN) {
        if (event->cbutton.state != SDL_PRESSED) return;
        switch (event->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_A:
            if (app->game.menuOpen) menuConfirm(app);
            else pressAnswer(app, BTN_A);
            break;
        case SDL_CONTROLLER_BUTTON_B:
            if (app->game.menuOpen) gameMenuActionCancel(&app->game);
            else pressAnswer(app, BTN_B);
            break;
        case SDL_CONTROLLER_BUTTON_X: pressAnswer(app, BTN_X); break;
        case SDL_CONTROLLER_BUTTON_Y: pressAnswer(app, BTN_Y); break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP: moveSelection(app, -1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: moveSelection(app, 1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: moveFindCursor(app, -1, 0); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: moveFindCursor(app, 1, 0); break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: replayAudio(app); break;
        case SDL_CONTROLLER_BUTTON_START:
        case SDL_CONTROLLER_BUTTON_BACK: gameToggleMenu(&app->game); break;
        default: break;
        }
        return;
    }
    if (event->type == SDL_KEYDOWN && !event->key.repeat) {
        switch (event->key.keysym.sym) {
        case SDLK_a:
            if (app->game.menuOpen) menuConfirm(app);
            else pressAnswer(app, BTN_A);
            break;
        case SDLK_b:
            if (app->game.menuOpen) gameMenuActionCancel(&app->game);
            else pressAnswer(app, BTN_B);
            break;
        case SDLK_x: pressAnswer(app, BTN_X); break;
        case SDLK_y: pressAnswer(app, BTN_Y); break;
        case SDLK_UP: moveSelection(app, -1); break;
        case SDLK_DOWN: moveSelection(app, 1); break;
        case SDLK_LEFT: moveFindCursor(app, -1, 0); break;
        case SDLK_RIGHT: moveFindCursor(app, 1, 0); break;
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
            if (app->game.menuOpen) menuConfirm(app);
            else pressAnswer(app, BTN_A);
            break;
        case SDLK_ESCAPE:
        case SDLK_p: gameToggleMenu(&app->game); break;
        case SDLK_r: replayAudio(app); break;
        default: break;
        }
    }
}

bool renderOffscreen(const Game *game, const WordBank *bank,
                     const BankChoice *choices, int choiceCount, const char *path)
{
    SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(
        0, VIEW_W, VIEW_H, 32, SDL_PIXELFORMAT_RGBA8888);
    if (!surface) {
        std::fprintf(stderr, "SDL_CreateRGBSurfaceWithFormat failed: %s\n", SDL_GetError());
        return false;
    }
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateSoftwareRenderer failed: %s\n", SDL_GetError());
        SDL_FreeSurface(surface);
        return false;
    }
    renderFrame(renderer, game, bank, choices, choiceCount);
    SDL_RenderPresent(renderer);
    bool ok = true;
    if (path && *path) {
        ok = SDL_SaveBMP(surface, path) == 0;
        if (!ok) std::fprintf(stderr, "SDL_SaveBMP failed: %s\n", SDL_GetError());
    }
    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
    return ok;
}

bool selfTest(const std::vector<std::filesystem::path> &bankPaths,
              const std::filesystem::path &bankDir)
{
    App app{};
    app.currentBank = nullptr;
    if (!loadBanks(&app, bankPaths, bankDir)) {
        std::fprintf(stderr, "FAIL: no word banks loaded\n");
        return false;
    }

    int failures = 0;
    auto check = [&](bool condition, const char *message) {
        if (!condition) {
            ++failures;
            std::fprintf(stderr, "FAIL: %s\n", message);
        }
    };
    auto nextQuestion = [](Game *g) { gameUpdate(g, g->feedbackMs + 1); };
    const WordBank &bank = *app.currentBank;
    int total = wordbankEntryCount(bank);
    check(total >= 4, "plugin bank has enough words");
    check(!wordbankName(bank).empty(), "plugin bank has a name");
    check(wordbankFindGlyph(bank, 0x82F9) != nullptr, "plugin carries Chinese glyph data");
    check(wordbankAudioCount(bank) >= 4, "plugin carries pronunciation audio");
    int audioSize = 0;
    int audioIndex = -1;
    for (int i = 0; i < total; ++i) {
        if (wordbankHasAudio(bank, i)) {
            audioIndex = i;
            break;
        }
    }
    check(audioIndex >= 0 && wordbankAudio(bank, audioIndex, &audioSize) != nullptr,
          "plugin audio payload is readable");
    check(audioSize > 44, "plugin audio is a WAV payload");
    {
        SDL_AudioSpec spec;
        Uint8 *wav = nullptr;
        Uint32 wavLen = 0;
        SDL_RWops *ops = SDL_RWFromConstMem(wordbankAudio(bank, audioIndex, nullptr), audioSize);
        bool loaded = ops && SDL_LoadWAV_RW(ops, 1, &spec, &wav, &wavLen) != nullptr;
        check(loaded && wavLen > 0, "plugin audio can be parsed by SDL");
        if (wav) SDL_FreeWAV(wav);
    }

    Game &game = app.game;
    gameInit(&game, 4242);
    gameSetBank(&game, &bank);
    check(game.phase == PHASE_TITLE, "starts on the title screen");
    game.phase = PHASE_MODE_SELECT;
    game.menuIndex = MODE_CLASSIC;
    gameMenuMove(&game, 1);
    check(game.menuIndex == MODE_COMBO, "mode selection moves down");
    gameMenuMove(&game, -1);
    gameMenuSelect(&game);
    check(game.phase == PHASE_BANK_SELECT && game.mode == MODE_CLASSIC,
          "mode selection leads to bank selection");
    game.bankIndex = 0;
    gameBankMove(&game, 1, (int)app.banks.size());
    check(game.bankIndex == (app.banks.size() > 1 ? 1 : 0), "bank selection moves");
    game.bankIndex = 0;
    gameBankSelect(&game, &bank);
    check(game.phase == PHASE_QUIZ && game.mode == MODE_CLASSIC,
          "bank selection starts a classic round");

    for (int step = 0; step < ROUND_QUESTIONS; ++step) {
        check(gameMeaning(&game)[0] != '\0', "question uses plugin meaning");
        std::vector<bool> seen(total, false);
        bool unique = true;
        for (int b = BTN_A; b <= BTN_Y; ++b) {
            int word = game.optionWord[b];
            if (word < 0 || word >= total || seen[word]) unique = false;
            if (word >= 0 && word < total) seen[word] = true;
            check(gameOptionWord(&game, b)[0] != '\0', "every button has a word");
        }
        check(unique, "four options are distinct words");
        check(game.optionWord[game.correctButton] == game.questionWord,
              "correct button maps to the Chinese prompt");

        if (step == 1) {
            int scoreBefore = game.score;
            gameAnswer(&game, (game.correctButton + 1) % 4);
            check(game.score == scoreBefore, "wrong answer adds no point");
        } else {
            int scoreBefore = game.score;
            gameAnswer(&game, game.correctButton);
            check(game.score > scoreBefore, "correct answer adds points");
        }
        nextQuestion(&game);
    }
    check(game.phase == PHASE_RESULT, "ten questions end the round");

    Game combo;
    gameInit(&combo, 777);
    gameSetBank(&combo, &bank);
    combo.phase = PHASE_MODE_SELECT;
    combo.menuIndex = MODE_COMBO;
    gameMenuSelect(&combo);
    gameBankSelect(&combo, &bank);
    for (int i = 1; i <= 6; ++i) {
        gameAnswer(&combo, combo.correctButton);
        int expected = i >= 6 ? 3 : (i >= 3 ? 2 : 1);
        check(combo.lastGain == expected, "combo mode increases reward with streak");
        nextQuestion(&combo);
    }
    check(combo.score == 11, "combo mode total matches escalating rewards");

    Game timed;
    gameInit(&timed, 888);
    gameSetBank(&timed, &bank);
    timed.phase = PHASE_MODE_SELECT;
    timed.menuIndex = MODE_TIMED;
    gameMenuSelect(&timed);
    gameBankSelect(&timed, &bank);
    timed.questionMs = 2900;
    gameAnswer(&timed, timed.correctButton);
    check(timed.lastGain == 3, "fast answers earn three points");
    nextQuestion(&timed);
    timed.questionMs = 5000;
    gameAnswer(&timed, timed.correctButton);
    check(timed.lastGain == 2, "medium answers earn two points");
    nextQuestion(&timed);
    int beforeTimeout = timed.score;
    gameUpdate(&timed, 8100);
    check(timed.timedOut == 1, "timeout is flagged");
    check(timed.score == beforeTimeout, "timeout adds no point");

    Game grow;
    gameInit(&grow, 999);
    gameSetBank(&grow, &bank);
    grow.phase = PHASE_MODE_SELECT;
    grow.menuIndex = MODE_GROW;
    gameMenuSelect(&grow);
    gameBankSelect(&grow, &bank);
    gameAnswer(&grow, grow.correctButton);
    nextQuestion(&grow);
    gameAnswer(&grow, grow.correctButton);
    check(grow.hearts == 4, "grow mode awards hearts");
    check(grow.petLevel == 2 && grow.levelUp == 1, "pet evolves at the first threshold");

    Game listen;
    gameInit(&listen, 321);
    gameSetBank(&listen, &bank);
    listen.phase = PHASE_MODE_SELECT;
    listen.menuIndex = MODE_LISTEN;
    gameMenuSelect(&listen);
    gameBankSelect(&listen, &bank);
    check(listen.mode == MODE_LISTEN, "listening mode is available for audio banks");
    check(listen.phase == PHASE_QUIZ, "listening mode starts a question");
    check(listen.orderCount == wordbankAudioCount(bank),
          "listening mode questions come from audio entries");
    check(wordbankHasAudio(bank, listen.questionWord),
          "listening question has pronunciation audio");
    check(listen.audioSerial > 0, "listening question requests audio playback");

    Game find;
    gameInit(&find, 2024);
    gameSetBank(&find, &bank);
    find.phase = PHASE_MODE_SELECT;
    find.menuIndex = MODE_FIND;
    gameMenuSelect(&find);
    check(find.phase == PHASE_BANK_SELECT && find.mode == MODE_FIND,
          "find mode goes on to bank selection");
    gameBankSelect(&find, &bank);
    check(find.mode == MODE_FIND && find.phase == PHASE_QUIZ,
          "find mode starts a grid question");
    check(gameModeAvailable(&find, MODE_FIND), "find mode is available for this bank");
    {
        std::string word = wordbankWord(bank, find.questionWord);
        bool gridOk = (int)word.size() == find.targetLen;
        for (int i = 0; i < find.targetLen && gridOk; ++i) {
            char c = word[(size_t)i];
            if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
            int gx = find.targetX + find.targetDx * i;
            int gy = find.targetY + find.targetDy * i;
            if (gx < 0 || gx >= FIND_GRID_SIZE || gy < 0 || gy >= FIND_GRID_SIZE ||
                find.grid[gy][gx] != c) {
                gridOk = false;
            }
        }
        check(gridOk, "find grid hides the target word");
    }
    {
        int scoreBefore = find.score;
        find.cursorX = find.targetX;
        find.cursorY = find.targetY;
        gameFindSelect(&find);
        check(find.anchorX == find.targetX && find.anchorY == find.targetY,
              "first A press marks the start cell");
        find.cursorX = find.targetX + find.targetDx * (find.targetLen - 1);
        find.cursorY = find.targetY + find.targetDy * (find.targetLen - 1);
        gameFindSelect(&find);
        check(find.phase == PHASE_FEEDBACK && find.correct && find.score > scoreBefore,
              "finding the hidden word scores");
        nextQuestion(&find);
        check(find.phase == PHASE_QUIZ, "find mode continues after feedback");
    }

    Game menu;
    gameInit(&menu, 123);
    gameSetBank(&menu, &bank);
    menu.phase = PHASE_MODE_SELECT;
    gameMenuSelect(&menu);
    gameBankSelect(&menu, &bank);
    gameToggleMenu(&menu);
    check(menu.menuOpen == 1, "Start opens the exit menu");
    gameMenuActionMove(&menu, 2);
    check(menu.pauseMenuIndex == MENU_QUIT, "menu wraps to quit");
    gameMenuActionConfirm(&menu);
    check(menu.quitRequested == 1, "quit menu requests exit");

    check(renderOffscreen(&game, &bank, app.choices.data(), (int)app.choices.size(), nullptr),
          "plugin-backed quiz frame renders");
    game.phase = PHASE_BANK_SELECT;
    check(renderOffscreen(&game, &bank, app.choices.data(), (int)app.choices.size(), nullptr),
          "bank select frame renders");
    check(renderOffscreen(&listen, &bank, app.choices.data(), (int)app.choices.size(), nullptr),
          "listening question frame renders");
    game.phase = PHASE_MODE_SELECT;
    game.menuIndex = MODE_FIND;
    check(renderOffscreen(&game, &bank, app.choices.data(), (int)app.choices.size(), nullptr),
          "six-mode select frame renders");
    check(renderOffscreen(&find, &bank, app.choices.data(), (int)app.choices.size(), nullptr),
          "find grid frame renders");
    find.phase = PHASE_FEEDBACK;
    check(renderOffscreen(&find, &bank, app.choices.data(), (int)app.choices.size(), nullptr),
          "find feedback frame renders");
    game.menuOpen = 1;
    check(renderOffscreen(&game, &bank, app.choices.data(), (int)app.choices.size(), nullptr),
          "exit menu overlay renders");

    if (failures == 0) {
        std::printf("wordpet self-test: PASS\n");
        return true;
    }
    std::printf("wordpet self-test: %d failure(s)\n", failures);
    return false;
}

bool saveScreenshot(const char *path, unsigned seed, int screen, App &app)
{
    Game game;
    gameInit(&game, seed ? seed : 20261210u);
    gameSetBank(&game, app.currentBank);
    if (screen == 1) {
        game.phase = PHASE_BANK_SELECT;
        game.menuIndex = 1;
        return renderOffscreen(&game, app.currentBank, app.choices.data(),
                               (int)app.choices.size(), path);
    }
    if (screen == 2) {
        game.phase = PHASE_MODE_SELECT;
        game.menuIndex = MODE_LISTEN;
        return renderOffscreen(&game, app.currentBank, app.choices.data(),
                               (int)app.choices.size(), path);
    }
    if (screen == 3) {
        game.phase = PHASE_QUIZ;
        game.menuOpen = 1;
        return renderOffscreen(&game, app.currentBank, app.choices.data(),
                               (int)app.choices.size(), path);
    }
    if (screen == 4) {
        game.phase = PHASE_MODE_SELECT;
        game.menuIndex = MODE_LISTEN;
        gameMenuSelect(&game);
        gameBankSelect(&game, app.currentBank);
        game.animMs = 1234;
        return renderOffscreen(&game, app.currentBank, app.choices.data(),
                               (int)app.choices.size(), path);
    }
    if (screen == 5) {
        game.phase = PHASE_MODE_SELECT;
        game.menuIndex = MODE_FIND;
        gameMenuSelect(&game);
        gameBankSelect(&game, app.currentBank);
        game.animMs = 1234;
        return renderOffscreen(&game, app.currentBank, app.choices.data(),
                               (int)app.choices.size(), path);
    }
    gameStartRound(&game);
    game.animMs = 1234;
    return renderOffscreen(&game, app.currentBank, app.choices.data(),
                           (int)app.choices.size(), path);
}

} // namespace

int main(int argc, char **argv)
{
    unsigned seed = 0;
    const char *screenshot = nullptr;
    int screenshotScreen = 0;
    bool test = false;
    bool audioCheck = false;
    std::vector<std::filesystem::path> bankPaths;
    std::filesystem::path bankDir = "banks";

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--self-test") == 0) test = true;
        else if (std::strcmp(argv[i], "--audio-check") == 0) audioCheck = true;
        else if (std::strcmp(argv[i], "--bank") == 0 && i + 1 < argc) bankPaths.push_back(argv[++i]);
        else if (std::strcmp(argv[i], "--banks-dir") == 0 && i + 1 < argc) bankDir = argv[++i];
        else if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) screenshot = argv[++i];
        else if (std::strcmp(argv[i], "--screenshot-banks") == 0 && i + 1 < argc) {
            screenshot = argv[++i];
            screenshotScreen = 1;
        } else if (std::strcmp(argv[i], "--screenshot-modes") == 0 && i + 1 < argc) {
            screenshot = argv[++i];
            screenshotScreen = 2;
        } else if (std::strcmp(argv[i], "--screenshot-menu") == 0 && i + 1 < argc) {
            screenshot = argv[++i];
            screenshotScreen = 3;
        } else if (std::strcmp(argv[i], "--screenshot-listen") == 0 && i + 1 < argc) {
            screenshot = argv[++i];
            screenshotScreen = 4;
        } else if (std::strcmp(argv[i], "--screenshot-find") == 0 && i + 1 < argc) {
            screenshot = argv[++i];
            screenshotScreen = 5;
        } else if (std::strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (unsigned)std::strtoul(argv[++i], nullptr, 0);
        }
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0) {
        std::fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    App app{};
    app.pad = nullptr;
    app.running = 1;
    app.currentBank = nullptr;
    if (!loadBanks(&app, bankPaths, bankDir)) {
        std::fprintf(stderr, "no valid .wbp word banks found in %s\n", bankDir.u8string().c_str());
        SDL_Quit();
        return 1;
    }
    gameInit(&app.game, seed ? seed : (unsigned)SDL_GetTicks());
    gameSetBank(&app.game, app.currentBank);

    int result = 0;
    if (test) {
        result = selfTest(bankPaths, bankDir) ? 0 : 1;
        SDL_Quit();
        return result;
    }
    if (screenshot) {
        result = saveScreenshot(screenshot, seed, screenshotScreen, app) ? 0 : 1;
        SDL_Quit();
        return result;
    }
    if (audioCheck) {
        int size = 0;
        const unsigned char *audio = nullptr;
        int count = wordbankEntryCount(*app.currentBank);
        for (int i = 0; i < count && !audio; ++i) {
            audio = wordbankAudio(*app.currentBank, i, &size);
        }
        bool ok = audioInit() && audio && audioPlayWav(audio, size);
        if (ok) SDL_Delay(1200);
        audioShutdown();
        std::printf("wordpet audio-check: %s\n", ok ? "PASS" : "FAIL");
        SDL_Quit();
        return ok ? 0 : 1;
    }

    audioInit();
    Uint32 flags = SDL_WINDOW_SHOWN;
    if (std::getenv("R36S_FULLSCREEN")) flags |= SDL_WINDOW_FULLSCREEN;
    SDL_Window *window = SDL_CreateWindow("Word Pet", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, VIEW_W, VIEW_H, flags);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        audioShutdown();
        SDL_Quit();
        return 1;
    }
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        audioShutdown();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_RenderSetLogicalSize(renderer, VIEW_W, VIEW_H);
    SDL_ShowCursor(SDL_DISABLE);

    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            app.pad = SDL_GameControllerOpen(i);
            if (app.pad) break;
        }
    }

    Uint32 previous = SDL_GetTicks();
    while (app.running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) handleEvent(&app, &event);
        if (app.game.quitRequested) app.running = 0;
        if (!app.running) break;

        Uint32 now = SDL_GetTicks();
        int dtMs = (int)(now - previous);
        if (dtMs > 100) dtMs = 100;
        previous = now;
        gameUpdate(&app.game, dtMs);
        updateAudio(&app);

        renderFrame(renderer, &app.game, app.currentBank,
                    app.choices.data(), (int)app.choices.size());
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    if (app.pad) SDL_GameControllerClose(app.pad);
    audioShutdown();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
