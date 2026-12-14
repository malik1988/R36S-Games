#ifndef R36S_WORDPET_GAME_H
#define R36S_WORDPET_GAME_H

#include "wordbank.h"

#define ROUND_QUESTIONS 10
#define FIND_GRID_SIZE 8
#define FIND_MIN_LEN 4
#define FIND_MAX_LEN 8

enum GamePhase {
    PHASE_TITLE = 0,
    PHASE_BANK_SELECT,
    PHASE_MODE_SELECT,
    PHASE_QUIZ,
    PHASE_FEEDBACK,
    PHASE_RESULT
};

enum GameMode {
    MODE_CLASSIC = 0,
    MODE_COMBO,
    MODE_TIMED,
    MODE_GROW,
    MODE_LISTEN,
    MODE_FIND,
    MODE_COUNT
};

enum MenuAction {
    MENU_RESUME = 0,
    MENU_RESTART,
    MENU_QUIT,
    MENU_ACTION_COUNT
};

/* Physical buttons. Layout: X top, Y left, A right, B bottom. */
enum AnswerButton {
    BTN_A = 0,
    BTN_B = 1,
    BTN_X = 2,
    BTN_Y = 3
};

enum PetMood {
    PET_IDLE = 0,
    PET_HAPPY,
    PET_SAD
};

struct Game {
    GamePhase phase;
    GameMode mode;
    const WordBank *bank;
    unsigned rng;
    int questionIndex;
    int orderCount;
    int answered;
    int score;
    int combo;
    int bestCombo;
    int questionWord;
    int bankIndex;
    int order[WORDBANK_MAX_ENTRIES];
    int optionWord[4];
    int correctButton;
    int selectedButton;
    int correct;
    int feedbackMs;
    int questionMs;
    int animMs;
    int petMood;
    int petMoodMs;
    int menuOpen;
    int menuIndex;
    int pauseMenuIndex;
    int quitRequested;
    int lastGain;
    int hearts;
    int petLevel;
    int levelUp;
    int timedOut;
    int audioSerial;
    /* Find-the-word mode state. */
    char grid[FIND_GRID_SIZE][FIND_GRID_SIZE];
    int cursorX;
    int cursorY;
    int anchorX;
    int anchorY;
    int targetX;
    int targetY;
    int targetDx;
    int targetDy;
    int targetLen;
};

void gameInit(Game *game, unsigned seed);
void gameSetBank(Game *game, const WordBank *bank);
void gameBankMove(Game *game, int delta, int bankCount);
void gameBankSelect(Game *game, const WordBank *bank);
void gameMenuMove(Game *game, int delta);
void gameMenuSelect(Game *game);
void gameStartRound(Game *game);
void gameAnswer(Game *game, int button);
void gameFindMove(Game *game, int dx, int dy);
void gameFindSelect(Game *game);
void gameFindCancel(Game *game);
void gameUpdate(Game *game, int dtMs);
void gameToggleMenu(Game *game);
void gameMenuActionMove(Game *game, int delta);
void gameMenuActionConfirm(Game *game);
void gameMenuActionCancel(Game *game);
const char *gameMeaning(const Game *game);
const char *gameOptionWord(const Game *game, int button);
const char *gameModeName(int mode);
const char *gameModeDescription(int mode);
const char *gameModeTag(int mode);
bool gameModeAvailable(const Game *game, int mode);

#endif
