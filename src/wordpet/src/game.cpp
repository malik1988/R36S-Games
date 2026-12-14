#include "game.h"
#include "strings.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string.h>

namespace {

const int TIMEOUT_MS = 8000;

unsigned nextRandom(Game *game)
{
    unsigned x = game->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    game->rng = x ? x : 0x9E3779B9u;
    return game->rng;
}

int randomBelow(Game *game, int count)
{
    return count > 0 ? (int)(nextRandom(game) % (unsigned)count) : 0;
}

void shuffleInts(Game *game, int *values, int count)
{
    for (int i = count - 1; i > 0; --i) {
        int j = randomBelow(game, i + 1);
        int tmp = values[i];
        values[i] = values[j];
        values[j] = tmp;
    }
}

int levelForHearts(int hearts)
{
    if (hearts >= 18) return 4;
    if (hearts >= 10) return 3;
    if (hearts >= 4) return 2;
    return 1;
}

char upperLetter(char c)
{
    return (c >= 'a' && c <= 'z') ? (char)(c - 'a' + 'A') : c;
}

std::string targetWord(const Game *game)
{
    if (!game || !game->bank) return std::string();
    const std::string &word = wordbankWord(*game->bank, game->questionWord);
    std::string upper;
    upper.reserve(word.size());
    for (char c : word) upper.push_back(upperLetter(c));
    return upper;
}

bool findableWord(const WordBank &bank, int index)
{
    const std::string &word = wordbankWord(bank, index);
    if ((int)word.size() < FIND_MIN_LEN || (int)word.size() > FIND_MAX_LEN) return false;
    for (char c : word) {
        char u = upperLetter(c);
        if (u < 'A' || u > 'Z') return false;
    }
    return true;
}

int findableCount(const WordBank &bank)
{
    int total = wordbankEntryCount(bank);
    int count = 0;
    for (int i = 0; i < total; ++i) {
        if (findableWord(bank, i)) ++count;
    }
    return count;
}

void fillRandomLetters(Game *game)
{
    static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    for (int y = 0; y < FIND_GRID_SIZE; ++y) {
        for (int x = 0; x < FIND_GRID_SIZE; ++x) {
            game->grid[y][x] = alphabet[randomBelow(game, 26)];
        }
    }
}

void buildFindGrid(Game *game)
{
    std::string word = targetWord(game);
    int len = (int)word.size();
    if (len < FIND_MIN_LEN || len > FIND_MAX_LEN) {
        game->phase = PHASE_TITLE;
        return;
    }
    bool placed = false;
    for (int attempt = 0; attempt < 120 && !placed; ++attempt) {
        fillRandomLetters(game);
        int dir = randomBelow(game, 8);
        static const int dx[8] = {1, 1, 0, -1, -1, -1, 0, 1};
        static const int dy[8] = {0, 1, 1, 1, 0, -1, -1, -1};
        int sxMax = FIND_GRID_SIZE - 1;
        int syMax = FIND_GRID_SIZE - 1;
        int sxMin = 0;
        int syMin = 0;
        if (dx[dir] > 0) sxMax = FIND_GRID_SIZE - len;
        else if (dx[dir] < 0) sxMin = len - 1;
        if (dy[dir] > 0) syMax = FIND_GRID_SIZE - len;
        else if (dy[dir] < 0) syMin = len - 1;
        if (sxMax < sxMin || syMax < syMin) continue;
        int sx = sxMin + randomBelow(game, sxMax - sxMin + 1);
        int sy = syMin + randomBelow(game, syMax - syMin + 1);
        for (int i = 0; i < len; ++i) {
            game->grid[sy + dy[dir] * i][sx + dx[dir] * i] = word[i];
        }
        game->targetX = sx;
        game->targetY = sy;
        game->targetDx = dx[dir];
        game->targetDy = dy[dir];
        game->targetLen = len;
        placed = true;
    }
    if (!placed) {
        game->phase = PHASE_TITLE;
        return;
    }
    game->cursorX = 0;
    game->cursorY = 0;
    game->anchorX = -1;
    game->anchorY = -1;
    game->selectedButton = -1;
    game->correct = 0;
    game->questionMs = 0;
    game->lastGain = 0;
    game->levelUp = 0;
    game->timedOut = 0;
    game->phase = PHASE_QUIZ;
}

void awardCorrect(Game *game)
{
    int gain = 1;
    ++game->combo;
    if (game->combo > game->bestCombo) game->bestCombo = game->combo;

    switch (game->mode) {
    case MODE_COMBO:
        gain = 1 + std::min(2, game->combo / 3);
        break;
    case MODE_TIMED:
        gain = game->questionMs <= 3000 ? 3
             : game->questionMs <= 6000 ? 2 : 1;
        break;
    case MODE_GROW:
        game->hearts += 2;
        {
            int newLevel = levelForHearts(game->hearts);
            if (newLevel > game->petLevel) {
                game->petLevel = newLevel;
                game->levelUp = 1;
            }
        }
        break;
    case MODE_CLASSIC:
    case MODE_FIND:
    default:
        break;
    }

    game->correct = 1;
    game->lastGain = gain;
    game->score += gain;
    game->petMood = PET_HAPPY;
    game->petMoodMs = game->levelUp ? 2200 : 1500;
    game->feedbackMs = 1700;
    ++game->answered;
    game->phase = PHASE_FEEDBACK;
}

void setupQuestion(Game *game)
{
    int total = game->bank ? wordbankEntryCount(*game->bank) : 0;
    if (total < 4) {
        game->phase = PHASE_TITLE;
        return;
    }
    int pool = game->orderCount > 0 ? game->orderCount : total;
    int index = pool > 0 ? game->questionIndex % pool : 0;
    game->questionWord = game->order[index];
    ++game->audioSerial;
    if (game->mode == MODE_FIND) {
        buildFindGrid(game);
        return;
    }
    int candidates[WORDBANK_MAX_ENTRIES];
    int count = 0;
    for (int i = 0; i < total; ++i) {
        if (i != game->questionWord) candidates[count++] = i;
    }
    shuffleInts(game, candidates, count);

    game->optionWord[0] = game->questionWord;
    for (int i = 1; i < 4; ++i) game->optionWord[i] = candidates[i - 1];
    shuffleInts(game, game->optionWord, 4);

    game->correctButton = 0;
    for (int i = 0; i < 4; ++i) {
        if (game->optionWord[i] == game->questionWord) game->correctButton = i;
    }
    game->selectedButton = -1;
    game->correct = 0;
    game->questionMs = 0;
    game->lastGain = 0;
    game->levelUp = 0;
    game->timedOut = 0;
    game->phase = PHASE_QUIZ;
}

void markWrong(Game *game, bool timedOut)
{
    game->correct = 0;
    game->lastGain = 0;
    game->combo = 0;
    game->levelUp = 0;
    game->timedOut = timedOut ? 1 : 0;
    game->petMood = PET_SAD;
    game->petMoodMs = 1500;
    game->feedbackMs = timedOut ? 1300 : 1700;
    ++game->answered;
    game->phase = PHASE_FEEDBACK;
}

} // namespace

void gameInit(Game *game, unsigned seed)
{
    memset(game, 0, sizeof(*game));
    game->rng = seed ? seed : 0x1234567u;
    game->phase = PHASE_TITLE;
    game->mode = MODE_CLASSIC;
    game->bank = nullptr;
    game->menuIndex = MODE_CLASSIC;
    game->selectedButton = -1;
    game->petMood = PET_IDLE;
}

void gameSetBank(Game *game, const WordBank *bank)
{
    if (!game) return;
    game->bank = bank;
}

void gameBankMove(Game *game, int delta, int bankCount)
{
    if (!game || game->phase != PHASE_BANK_SELECT || bankCount <= 0) return;
    game->bankIndex += delta;
    if (game->bankIndex < 0) game->bankIndex = bankCount - 1;
    if (game->bankIndex >= bankCount) game->bankIndex = 0;
}

void gameBankSelect(Game *game, const WordBank *bank)
{
    if (!game || !bank) return;
    game->bank = bank;
    if (!gameModeAvailable(game, (int)game->mode)) game->mode = MODE_CLASSIC;
    gameStartRound(game);
}

void gameMenuMove(Game *game, int delta)
{
    if (!game || game->phase != PHASE_MODE_SELECT) return;
    game->menuIndex += delta;
    if (game->menuIndex < 0) game->menuIndex = MODE_COUNT - 1;
    if (game->menuIndex >= MODE_COUNT) game->menuIndex = 0;
}

void gameMenuSelect(Game *game)
{
    if (!game || game->phase != PHASE_MODE_SELECT) return;
    int mode = game->menuIndex;
    if (mode < 0 || mode >= MODE_COUNT) mode = MODE_CLASSIC;
    game->mode = (GameMode)mode;
    game->phase = PHASE_BANK_SELECT;
}

void gameStartRound(Game *game)
{
    if (!game) return;
    int total = game->bank ? wordbankEntryCount(*game->bank) : 0;
    if (total < 4) {
        game->phase = PHASE_BANK_SELECT;
        return;
    }
    game->questionIndex = 0;
    game->answered = 0;
    game->score = 0;
    game->combo = 0;
    game->bestCombo = 0;
    game->feedbackMs = 0;
    game->questionMs = 0;
    game->petMood = PET_IDLE;
    game->petMoodMs = 0;
    game->menuOpen = 0;
    game->pauseMenuIndex = MENU_RESUME;
    game->quitRequested = 0;
    game->lastGain = 0;
    game->hearts = 0;
    game->petLevel = 1;
    game->levelUp = 0;
    game->timedOut = 0;

    int pool = 0;
    if (game->mode == MODE_LISTEN) {
        for (int i = 0; i < total; ++i) {
            if (wordbankHasAudio(*game->bank, i)) game->order[pool++] = i;
        }
        if (pool < 4) {
            game->mode = MODE_CLASSIC;
            pool = 0;
        }
    } else if (game->mode == MODE_FIND) {
        for (int i = 0; i < total; ++i) {
            if (findableWord(*game->bank, i)) game->order[pool++] = i;
        }
        if (pool < 4) {
            game->mode = MODE_CLASSIC;
            pool = 0;
        }
    }
    if (pool == 0) {
        for (int i = 0; i < total; ++i) game->order[i] = i;
        pool = total;
    }
    game->orderCount = pool;
    shuffleInts(game, game->order, pool);
    setupQuestion(game);
}

void gameAnswer(Game *game, int button)
{
    if (!game || game->menuOpen || game->phase != PHASE_QUIZ || game->quitRequested) return;
    if (button < BTN_A || button > BTN_Y) return;

    game->selectedButton = button;
    game->correct = game->optionWord[button] == game->questionWord ? 1 : 0;
    if (!game->correct) {
        markWrong(game, false);
        return;
    }
    awardCorrect(game);
}

void gameFindMove(Game *game, int dx, int dy)
{
    if (!game || game->menuOpen || game->phase != PHASE_QUIZ) return;
    if (game->mode != MODE_FIND) return;
    dx = dx < 0 ? -1 : (dx > 0 ? 1 : 0);
    dy = dy < 0 ? -1 : (dy > 0 ? 1 : 0);
    game->cursorX = (game->cursorX + dx + FIND_GRID_SIZE) % FIND_GRID_SIZE;
    game->cursorY = (game->cursorY + dy + FIND_GRID_SIZE) % FIND_GRID_SIZE;
}

void gameFindCancel(Game *game)
{
    if (!game || game->mode != MODE_FIND) return;
    game->anchorX = -1;
    game->anchorY = -1;
}

void gameFindSelect(Game *game)
{
    if (!game || game->menuOpen || game->phase != PHASE_QUIZ) return;
    if (game->mode != MODE_FIND) return;

    if (game->anchorX < 0 || game->anchorY < 0) {
        game->anchorX = game->cursorX;
        game->anchorY = game->cursorY;
        return;
    }

    int ax = game->anchorX;
    int ay = game->anchorY;
    int dx = game->cursorX - ax;
    int dy = game->cursorY - ay;
    game->anchorX = -1;
    game->anchorY = -1;
    if (dx == 0 && dy == 0) return;

    int stepX = dx < 0 ? -1 : (dx > 0 ? 1 : 0);
    int stepY = dy < 0 ? -1 : (dy > 0 ? 1 : 0);
    int steps = std::max(std::abs(dx), std::abs(dy)) + 1;
    if (std::abs(dx) != 0 && std::abs(dy) != 0 && std::abs(dx) != std::abs(dy)) return;
    if (steps != game->targetLen) {
        markWrong(game, false);
        return;
    }

    std::string word = targetWord(game);
    for (int i = 0; i < steps; ++i) {
        int x = ax + stepX * i;
        int y = ay + stepY * i;
        if (x < 0 || x >= FIND_GRID_SIZE || y < 0 || y >= FIND_GRID_SIZE) {
            markWrong(game, false);
            return;
        }
        if (game->grid[y][x] != word[i]) {
            markWrong(game, false);
            return;
        }
    }
    awardCorrect(game);
}

void gameUpdate(Game *game, int dtMs)
{
    if (!game || game->quitRequested) return;
    game->animMs += dtMs;
    if (game->menuOpen) return;

    if (game->petMoodMs > 0) {
        game->petMoodMs -= dtMs;
        if (game->petMoodMs <= 0) {
            game->petMood = PET_IDLE;
            game->petMoodMs = 0;
        }
    }

    if (game->phase == PHASE_QUIZ && game->mode == MODE_TIMED) {
        game->questionMs += dtMs;
        if (game->questionMs >= TIMEOUT_MS) {
            game->selectedButton = -1;
            markWrong(game, true);
            return;
        }
    }

    if (game->phase != PHASE_FEEDBACK) return;
    game->feedbackMs -= dtMs;
    if (game->feedbackMs > 0) return;

    if (game->answered >= ROUND_QUESTIONS) {
        game->phase = PHASE_RESULT;
        return;
    }
    ++game->questionIndex;
    setupQuestion(game);
}

void gameToggleMenu(Game *game)
{
    if (!game) return;
    if (game->phase != PHASE_QUIZ && game->phase != PHASE_FEEDBACK) return;
    game->menuOpen = game->menuOpen ? 0 : 1;
    if (game->menuOpen) game->pauseMenuIndex = MENU_RESUME;
}

void gameMenuActionMove(Game *game, int delta)
{
    if (!game || !game->menuOpen) return;
    game->pauseMenuIndex += delta;
    if (game->pauseMenuIndex < 0) game->pauseMenuIndex = MENU_ACTION_COUNT - 1;
    if (game->pauseMenuIndex >= MENU_ACTION_COUNT) game->pauseMenuIndex = 0;
}

void gameMenuActionConfirm(Game *game)
{
    if (!game || !game->menuOpen) return;
    int action = game->pauseMenuIndex;
    game->menuOpen = 0;
    if (action == MENU_RESTART) gameStartRound(game);
    else if (action == MENU_QUIT) game->quitRequested = 1;
}

void gameMenuActionCancel(Game *game)
{
    if (!game) return;
    game->menuOpen = 0;
}

const char *gameMeaning(const Game *game)
{
    if (!game || !game->bank) return "";
    return wordbankMeaning(*game->bank, game->questionWord).c_str();
}

const char *gameOptionWord(const Game *game, int button)
{
    if (!game || !game->bank || button < BTN_A || button > BTN_Y) return "";
    return wordbankWord(*game->bank, game->optionWord[button]).c_str();
}

const char *gameModeName(int mode)
{
    switch (mode) {
    case MODE_COMBO: return STR_MODE_COMBO;
    case MODE_TIMED: return STR_MODE_TIMED;
    case MODE_GROW: return STR_MODE_GROW;
    case MODE_LISTEN: return STR_MODE_LISTEN;
    case MODE_FIND: return STR_MODE_FIND;
    case MODE_CLASSIC:
    default: return STR_MODE_CLASSIC;
    }
}

const char *gameModeDescription(int mode)
{
    switch (mode) {
    case MODE_COMBO: return STR_MODE_COMBO_DESC;
    case MODE_TIMED: return STR_MODE_TIMED_DESC;
    case MODE_GROW: return STR_MODE_GROW_DESC;
    case MODE_LISTEN: return STR_MODE_LISTEN_DESC;
    case MODE_FIND: return STR_MODE_FIND_DESC;
    case MODE_CLASSIC:
    default: return STR_MODE_CLASSIC_DESC;
    }
}

const char *gameModeTag(int mode)
{
    switch (mode) {
    case MODE_COMBO: return "COMBO";
    case MODE_TIMED: return "TIMED";
    case MODE_GROW: return "GROW";
    case MODE_LISTEN: return "LISTEN";
    case MODE_FIND: return "FIND";
    case MODE_CLASSIC:
    default: return "CLASSIC";
    }
}

bool gameModeAvailable(const Game *game, int mode)
{
    if (!game || !game->bank) return false;
    if (mode == MODE_LISTEN) return wordbankAudioCount(*game->bank) >= 4;
    if (mode == MODE_FIND) return findableCount(*game->bank) >= 4;
    return mode >= 0 && mode < MODE_COUNT;
}
