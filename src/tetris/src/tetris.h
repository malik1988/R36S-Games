#ifndef TETRIS_H
#define TETRIS_H

#ifdef __cplusplus
extern "C" {
#endif

#define TETRIS_BOARD_W 10
#define TETRIS_BOARD_H 22
#define TETRIS_VISIBLE_H 20
#define TETRIS_NEXT_COUNT 5
#define TETRIS_LOCK_DELAY_MS 500
#define TETRIS_MAX_LOCK_RESETS 15

#define TETRIS_EMPTY 0
#define TETRIS_I 1
#define TETRIS_O 2
#define TETRIS_T 3
#define TETRIS_S 4
#define TETRIS_Z 5
#define TETRIS_J 6
#define TETRIS_L 7

typedef enum {
    TETRIS_MODE_MARATHON = 0,
    TETRIS_MODE_SPRINT,
    TETRIS_MODE_ZEN,
    TETRIS_MODE_COUNT
} TetrisMode;

typedef enum {
    TETRIS_SFX_NONE = 0,
    TETRIS_SFX_MOVE,
    TETRIS_SFX_ROTATE,
    TETRIS_SFX_PLACE,
    TETRIS_SFX_CLEAR,
    TETRIS_SFX_TETRIS,
    TETRIS_SFX_HOLD,
    TETRIS_SFX_GAMEOVER,
    TETRIS_SFX_LEVELUP
} TetrisSfx;

typedef struct Tetris {
    int grid[TETRIS_BOARD_H][TETRIS_BOARD_W];
    int bag[7];
    int bagPos;
    int next[TETRIS_NEXT_COUNT];
    int hold;
    int holdUsed;
    int rng;
    int type;
    int rot;
    int x;
    int y;
    int score;
    int lines;
    int level;
    int combo;
    int backToBack;
    int gameOver;
    int paused;
    int mode;
    int elapsedMs;
    int gravityMs;
    int gravityAcc;
    int lockAcc;
    int lockResets;
    int grounded;
    int lastActionRotate;
    int lastClearLines;
    int lastClearTspin;
    int perfectClear;
    TetrisSfx sfx;
    int sfxParam;
} Tetris;

void tetris_init(Tetris *g, TetrisMode mode, unsigned seed);
void tetris_pieceCells(int type, int rot, int x, int y, int out[4][2]);
void tetris_ghostCells(const Tetris *g, int out[4][2]);
int tetris_canPlace(const Tetris *g, int type, int rot, int x, int y);
int tetris_move(Tetris *g, int dx, int dy);
int tetris_rotate(Tetris *g, int dir);
void tetris_softDrop(Tetris *g);
void tetris_hardDrop(Tetris *g);
void tetris_hold(Tetris *g);
void tetris_tick(Tetris *g, int dtMs);
void tetris_togglePause(Tetris *g);
TetrisSfx tetris_takeSfx(Tetris *g, int *param);
const char *tetris_modeName(TetrisMode mode);
const char *tetris_pieceName(int type);

#ifdef __cplusplus
}
#endif

#endif
