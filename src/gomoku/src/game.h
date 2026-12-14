#ifndef R36S_GOMOKU_GAME_H
#define R36S_GOMOKU_GAME_H

#define BOARD_N 15
#define BOARD_CELLS (BOARD_N * BOARD_N)

/* Board cell values double as the player colour. CELL_DRAW is only used by
   the game result, never stored on the board. */
enum CellValue {
    CELL_EMPTY = 0,
    CELL_BLACK = 1,
    CELL_WHITE = 2,
    CELL_DRAW = 3
};

enum GameMode {
    MODE_SINGLE = 0,
    MODE_VERSUS = 1
};

enum GameDifficulty {
    DIFF_EASY = 0,
    DIFF_NORMAL = 1,
    DIFF_HARD = 2
};

enum GamePhase {
    PHASE_MENU = 0,
    PHASE_PLAY = 1,
    PHASE_OVER = 2,
    PHASE_PAUSE = 3
};

enum SfxKind {
    SFX_NONE = 0,
    SFX_PLACE = 1,
    SFX_WIN = 2,
    SFX_LOSE = 3,
    SFX_BAD = 4,
    SFX_UNDO = 5,
    SFX_HINT = 6
};

enum PauseItem {
    PAUSE_RESUME = 0,
    PAUSE_RESTART = 1,
    PAUSE_MENU = 2,
    PAUSE_QUIT = 3,
    PAUSE_ITEM_COUNT = 4
};

struct Move {
    int x, y, player;
};

struct Game {
    int board[BOARD_N][BOARD_N];
    Move history[BOARD_CELLS];
    int moveCount;

    int turn;      /* CELL_BLACK or CELL_WHITE */
    int winner;    /* 0 while playing, colour, or CELL_DRAW */
    int winX1, winY1, winX2, winY2;

    int cursorX, cursorY;
    int lastX, lastY;               /* -1 when no stone yet */
    int hintX, hintY, hintTimer;    /* hint ring, milliseconds left */
    int placeX, placeY, placeAnim;  /* drop-in animation, milliseconds left */

    int phase;
    int mode;            /* active match mode */
    int difficulty;      /* active match difficulty */
    int menuIndex;       /* 0 single, 1 versus */
    int menuDifficulty;  /* difficulty selected in the menu */
    int pauseIndex;

    int aiDelay;   /* milliseconds until the AI plays */
    int thinkMs;   /* elapsed thinking time, drives the dots animation */
    int pulseMs;   /* global animation clock */

    int sfx;       /* pending sound, consumed by the app loop */
    unsigned rng;
};

void gameInit(Game *g, unsigned seed);
void gameResetBoard(Game *g);
void gameStartMatch(Game *g);
void gameRestart(Game *g);
void gameUpdate(Game *g, int dtMs);
bool gamePlaceStone(Game *g, int x, int y);
void gameUndo(Game *g);
void gameMoveCursor(Game *g, int dx, int dy);
void gameRequestHint(Game *g);

/* Pure look-ahead used by the AI, the hint system and the self-test. */
int gameAiChooseMove(Game *g, int difficulty);

int gameStoneAt(const Game *g, int x, int y);
bool gameHumanTurn(const Game *g);
bool gameAiTurnPending(const Game *g);
void gamePlayAiMove(Game *g);

const char *gameModeName(int mode);
const char *gameDifficultyName(int difficulty);

#endif
