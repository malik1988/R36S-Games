#include "tetris.h"

#include <string.h>

#define KICK_COUNT 5

static const int SHAPE_CELLS[7][4][4][2] = {
    /* I: 4x4 */
    {
        {{0, 1}, {1, 1}, {2, 1}, {3, 1}},
        {{2, 0}, {2, 1}, {2, 2}, {2, 3}},
        {{0, 2}, {1, 2}, {2, 2}, {3, 2}},
        {{1, 0}, {1, 1}, {1, 2}, {1, 3}}
    },
    /* O: 2x2 (four identical states) */
    {
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{0, 0}, {1, 0}, {0, 1}, {1, 1}}
    },
    /* T: 3x3 */
    {
        {{1, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{1, 0}, {1, 1}, {2, 1}, {1, 2}},
        {{0, 1}, {1, 1}, {2, 1}, {1, 2}},
        {{1, 0}, {0, 1}, {1, 1}, {1, 2}}
    },
    /* S: 3x3 */
    {
        {{1, 0}, {2, 0}, {0, 1}, {1, 1}},
        {{1, 0}, {1, 1}, {2, 1}, {2, 2}},
        {{1, 1}, {2, 1}, {0, 2}, {1, 2}},
        {{0, 0}, {0, 1}, {1, 1}, {1, 2}}
    },
    /* Z: 3x3 */
    {
        {{0, 0}, {1, 0}, {1, 1}, {2, 1}},
        {{2, 0}, {1, 1}, {2, 1}, {1, 2}},
        {{0, 1}, {1, 1}, {1, 2}, {2, 2}},
        {{1, 0}, {0, 1}, {1, 1}, {0, 2}}
    },
    /* J: 3x3 */
    {
        {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{1, 0}, {2, 0}, {1, 1}, {1, 2}},
        {{0, 1}, {1, 1}, {2, 1}, {2, 2}},
        {{1, 0}, {1, 1}, {0, 2}, {1, 2}}
    },
    /* L: 3x3 */
    {
        {{2, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{1, 0}, {1, 1}, {1, 2}, {2, 2}},
        {{0, 1}, {1, 1}, {2, 1}, {0, 2}},
        {{0, 0}, {1, 0}, {1, 1}, {1, 2}}
    }
};

/* SRS wall kicks, converted to y-down coordinates.
   Index: 0=0->R 1=R->0 2=R->2 3=2->R 4=2->L 5=L->2 6=L->0 7=0->L */
static const int KICK_JLSTZ[8][KICK_COUNT][2] = {
    {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}},
    {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}},
    {{0, 0}, {1, 0}, {1, 1}, {0, -2}, {1, -2}},
    {{0, 0}, {-1, 0}, {-1, -1}, {0, 2}, {-1, 2}},
    {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}},
    {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}},
    {{0, 0}, {-1, 0}, {-1, 1}, {0, -2}, {-1, -2}},
    {{0, 0}, {1, 0}, {1, -1}, {0, 2}, {1, 2}}
};

static const int KICK_I[8][KICK_COUNT][2] = {
    {{0, 0}, {-2, 0}, {1, 0}, {-2, 1}, {1, -2}},
    {{0, 0}, {2, 0}, {-1, 0}, {2, -1}, {-1, 2}},
    {{0, 0}, {-1, 0}, {2, 0}, {-1, -2}, {2, 1}},
    {{0, 0}, {1, 0}, {-2, 0}, {1, 2}, {-2, -1}},
    {{0, 0}, {2, 0}, {-1, 0}, {2, -1}, {-1, 2}},
    {{0, 0}, {-2, 0}, {1, 0}, {-2, 1}, {1, -2}},
    {{0, 0}, {1, 0}, {-2, 0}, {1, 2}, {-2, -1}},
    {{0, 0}, {-1, 0}, {2, 0}, {-1, -2}, {2, 1}}
};

static const char *PIECE_NAMES[8] = {
    "", "I", "O", "T", "S", "Z", "J", "L"
};

static const char *MODE_NAMES[TETRIS_MODE_COUNT] = {
    "MARATHON", "SPRINT 40", "ZEN"
};

static int kickIndex(int from, int to)
{
    if (from == 0 && to == 1) return 0;
    if (from == 1 && to == 0) return 1;
    if (from == 1 && to == 2) return 2;
    if (from == 2 && to == 1) return 3;
    if (from == 2 && to == 3) return 4;
    if (from == 3 && to == 2) return 5;
    if (from == 3 && to == 0) return 6;
    if (from == 0 && to == 3) return 7;
    return -1;
}

static int gravityForLevel(int level)
{
    int ms = 1000;
    int l;
    for (l = 2; l <= level; ++l) {
        ms = (ms * 80) / 100;
        if (ms < 40) ms = 40;
    }
    return ms;
}

static unsigned nextRandom(Tetris *g)
{
    unsigned x = (unsigned)g->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = (int)x;
    return x;
}

static void refillBag(Tetris *g)
{
    int i;
    for (i = 0; i < 7; ++i) g->bag[i] = i + 1;
    for (i = 6; i > 0; --i) {
        int j = (int)(nextRandom(g) % (unsigned)(i + 1));
        int tmp = g->bag[i];
        g->bag[i] = g->bag[j];
        g->bag[j] = tmp;
    }
    g->bagPos = 0;
}

static int bagNext(Tetris *g)
{
    if (g->bagPos >= 7) refillBag(g);
    return g->bag[g->bagPos++];
}

static void emitSfx(Tetris *g, TetrisSfx sfx, int param)
{
    g->sfx = sfx;
    g->sfxParam = param;
}

static void spawnType(Tetris *g, int type)
{
    g->type = type;
    g->rot = 0;
    g->x = 3;
    g->y = 0;
    g->holdUsed = 0;
    g->gravityAcc = 0;
    g->lockAcc = 0;
    g->lockResets = 0;
    g->grounded = 0;
    g->lastActionRotate = 0;
    if (!tetris_canPlace(g, g->type, g->rot, g->x, g->y)) {
        g->gameOver = 1;
        emitSfx(g, TETRIS_SFX_GAMEOVER, 0);
    }
}

static void spawnNext(Tetris *g)
{
    int i;
    int t = g->next[0];
    for (i = 0; i < TETRIS_NEXT_COUNT - 1; ++i) g->next[i] = g->next[i + 1];
    g->next[TETRIS_NEXT_COUNT - 1] = bagNext(g);
    spawnType(g, t);
}

void tetris_init(Tetris *g, TetrisMode mode, unsigned seed)
{
    int i;
    memset(g, 0, sizeof(*g));
    g->mode = (mode >= 0 && mode < TETRIS_MODE_COUNT) ? mode : TETRIS_MODE_MARATHON;
    g->rng = seed ? (int)seed : (int)0x9E3779B9;
    g->combo = -1;
    g->level = 1;
    g->bagPos = 7;
    g->gravityMs = gravityForLevel(1);
    for (i = 0; i < TETRIS_NEXT_COUNT; ++i) g->next[i] = bagNext(g);
    spawnNext(g);
}

void tetris_pieceCells(int type, int rot, int x, int y, int out[4][2])
{
    int idx = type >= TETRIS_I && type <= TETRIS_L ? type - TETRIS_I : 0;
    int r = rot & 3;
    int i;
    for (i = 0; i < 4; ++i) {
        out[i][0] = SHAPE_CELLS[idx][r][i][0] + x;
        out[i][1] = SHAPE_CELLS[idx][r][i][1] + y;
    }
}

int tetris_canPlace(const Tetris *g, int type, int rot, int x, int y)
{
    int cells[4][2];
    int i;
    tetris_pieceCells(type, rot, x, y, cells);
    for (i = 0; i < 4; ++i) {
        int px = cells[i][0];
        int py = cells[i][1];
        if (px < 0 || px >= TETRIS_BOARD_W || py >= TETRIS_BOARD_H) return 0;
        if (py >= 0 && g->grid[py][px] != TETRIS_EMPTY) return 0;
    }
    return 1;
}

void tetris_ghostCells(const Tetris *g, int out[4][2])
{
    int gy = g->y;
    while (tetris_canPlace(g, g->type, g->rot, g->x, gy + 1)) ++gy;
    tetris_pieceCells(g->type, g->rot, g->x, gy, out);
}

int tetris_move(Tetris *g, int dx, int dy)
{
    if (g->paused || g->gameOver) return 0;
    if (!tetris_canPlace(g, g->type, g->rot, g->x + dx, g->y + dy)) return 0;

    g->x += dx;
    g->y += dy;
    g->lastActionRotate = 0;
    if (dy == 0) emitSfx(g, TETRIS_SFX_MOVE, 0);

    if (!tetris_canPlace(g, g->type, g->rot, g->x, g->y + 1)) {
        if (!g->grounded && g->lockResets < TETRIS_MAX_LOCK_RESETS) {
            g->grounded = 1;
            g->lockAcc = 0;
            ++g->lockResets;
        } else {
            g->grounded = 1;
        }
    } else {
        g->grounded = 0;
        g->lockAcc = 0;
    }
    return 1;
}

int tetris_rotate(Tetris *g, int dir)
{
    int from, to, ki;
    int i;
    const int (*kicks)[KICK_COUNT][2];
    if (g->paused || g->gameOver) return 0;
    if (g->type == TETRIS_O) {
        g->lastActionRotate = 1;
        emitSfx(g, TETRIS_SFX_ROTATE, 0);
        return 1;
    }
    from = g->rot & 3;
    to = (from + (dir > 0 ? 1 : 3)) & 3;
    ki = kickIndex(from, to);
    if (ki < 0) return 0;
    kicks = (g->type == TETRIS_I) ? KICK_I : KICK_JLSTZ;

    for (i = 0; i < KICK_COUNT; ++i) {
        int nx = g->x + kicks[ki][i][0];
        int ny = g->y + kicks[ki][i][1];
        if (tetris_canPlace(g, g->type, to, nx, ny)) {
            g->rot = to;
            g->x = nx;
            g->y = ny;
            g->lastActionRotate = 1;
            emitSfx(g, TETRIS_SFX_ROTATE, 0);
            if (tetris_canPlace(g, g->type, g->rot, g->x, g->y + 1)) {
                g->grounded = 0;
                g->lockAcc = 0;
            } else if (g->lockResets < TETRIS_MAX_LOCK_RESETS) {
                g->grounded = 1;
                g->lockAcc = 0;
                ++g->lockResets;
            }
            return 1;
        }
    }
    return 0;
}

static int cornerCount(const Tetris *g)
{
    static const int corners[4][2] = {{-1, -1}, {1, -1}, {-1, 1}, {1, 1}};
    int cx = g->x + 1;
    int cy = g->y + 1;
    int n = 0;
    int i;
    for (i = 0; i < 4; ++i) {
        int px = cx + corners[i][0];
        int py = cy + corners[i][1];
        if (px < 0 || px >= TETRIS_BOARD_W || py >= TETRIS_BOARD_H) {
            ++n;
        } else if (py >= 0 && g->grid[py][px] != TETRIS_EMPTY) {
            ++n;
        }
    }
    return n;
}

static int clearFullLines(Tetris *g)
{
    int y;
    int cleared = 0;
    for (y = TETRIS_BOARD_H - 1; y >= 0; --y) {
        int x;
        int full = 1;
        for (x = 0; x < TETRIS_BOARD_W; ++x) {
            if (g->grid[y][x] == TETRIS_EMPTY) {
                full = 0;
                break;
            }
        }
        if (full) {
            ++cleared;
            for (x = y; x > 0; --x) {
                memcpy(g->grid[x], g->grid[x - 1], sizeof(int) * TETRIS_BOARD_W);
            }
            memset(g->grid[0], 0, sizeof(int) * TETRIS_BOARD_W);
            ++y;
        }
    }
    return cleared;
}

static int boardIsEmpty(const Tetris *g)
{
    int x, y;
    for (y = 0; y < TETRIS_BOARD_H; ++y) {
        for (x = 0; x < TETRIS_BOARD_W; ++x) {
            if (g->grid[y][x] != TETRIS_EMPTY) return 0;
        }
    }
    return 1;
}

static void applyScore(Tetris *g, int cleared, int tspin, int perfect)
{
    static const int lineScore[5] = {0, 100, 300, 500, 800};
    int base = 0;
    int difficult;
    int oldLevel = g->level;
    if (tspin) {
        if (cleared <= 0) base = 400;
        else if (cleared == 1) base = 800;
        else if (cleared == 2) base = 1200;
        else base = 1600;
    } else {
        base = lineScore[cleared < 4 ? cleared : 4];
    }
    difficult = (cleared == 4 || tspin) ? 1 : 0;
    if (cleared > 0) {
        if (difficult && g->backToBack) base = (base * 3) / 2;
        g->backToBack = difficult;
        ++g->combo;
        if (g->combo > 0) base += 50 * g->combo * g->level;
    } else {
        g->combo = -1;
        if (!tspin) g->backToBack = 0;
    }
    if (perfect && cleared > 0) base += 1200 * g->level;
    g->score += base * g->level;

    g->lines += cleared;
    g->level = 1 + g->lines / 10;
    g->gravityMs = gravityForLevel(g->level);
    if (g->level > oldLevel) emitSfx(g, TETRIS_SFX_LEVELUP, g->level);
}

static void lockPiece(Tetris *g)
{
    int cells[4][2];
    int i;
    int tspin;
    int cleared;
    int perfect;
    tetris_pieceCells(g->type, g->rot, g->x, g->y, cells);
    for (i = 0; i < 4; ++i) {
        int px = cells[i][0];
        int py = cells[i][1];
        if (px >= 0 && px < TETRIS_BOARD_W && py >= 0 && py < TETRIS_BOARD_H) {
            g->grid[py][px] = g->type;
        }
    }
    tspin = (g->type == TETRIS_T && g->lastActionRotate && cornerCount(g) >= 3) ? 1 : 0;
    cleared = clearFullLines(g);
    perfect = boardIsEmpty(g) ? 1 : 0;
    g->lastClearLines = cleared;
    g->lastClearTspin = tspin;
    g->perfectClear = perfect;
    applyScore(g, cleared, tspin, perfect);

    if (cleared > 0) {
        emitSfx(g, (cleared == 4 || tspin) ? TETRIS_SFX_TETRIS : TETRIS_SFX_CLEAR, cleared);
    } else {
        emitSfx(g, TETRIS_SFX_PLACE, 0);
    }
    spawnNext(g);
}

void tetris_softDrop(Tetris *g)
{
    if (g->paused || g->gameOver) return;
    if (tetris_move(g, 0, 1)) ++g->score;
}

void tetris_hardDrop(Tetris *g)
{
    int dropped = 0;
    if (g->paused || g->gameOver) return;
    while (tetris_move(g, 0, 1)) ++dropped;
    g->score += dropped * 2;
    g->lastActionRotate = 0;
    lockPiece(g);
}

void tetris_hold(Tetris *g)
{
    int t;
    if (g->paused || g->gameOver || g->holdUsed) return;
    t = g->hold;
    g->hold = g->type;
    if (t == TETRIS_EMPTY) {
        spawnNext(g);
    } else {
        spawnType(g, t);
    }
    g->holdUsed = 1;
    emitSfx(g, TETRIS_SFX_HOLD, 0);
}

void tetris_tick(Tetris *g, int dtMs)
{
    if (g->paused || g->gameOver) return;
    if (dtMs < 0) dtMs = 0;
    if (dtMs > 100) dtMs = 100;
    g->elapsedMs += dtMs;

    if (g->mode == TETRIS_MODE_SPRINT && g->lines >= 40) {
        g->gameOver = 1;
        emitSfx(g, TETRIS_SFX_GAMEOVER, 0);
        return;
    }

    g->gravityAcc += dtMs;
    while (g->gravityAcc >= g->gravityMs) {
        g->gravityAcc -= g->gravityMs;
        if (!tetris_move(g, 0, 1)) break;
    }

    if (!tetris_canPlace(g, g->type, g->rot, g->x, g->y + 1)) {
        g->grounded = 1;
        g->lockAcc += dtMs;
        if (g->lockAcc >= TETRIS_LOCK_DELAY_MS) lockPiece(g);
    } else {
        g->grounded = 0;
        g->lockAcc = 0;
    }
}

void tetris_togglePause(Tetris *g)
{
    if (!g->gameOver) g->paused = !g->paused;
}

TetrisSfx tetris_takeSfx(Tetris *g, int *param)
{
    TetrisSfx s = g->sfx;
    if (param) *param = g->sfxParam;
    g->sfx = TETRIS_SFX_NONE;
    g->sfxParam = 0;
    return s;
}

const char *tetris_modeName(TetrisMode mode)
{
    if (mode < 0 || mode >= TETRIS_MODE_COUNT) return "UNKNOWN";
    return MODE_NAMES[mode];
}

const char *tetris_pieceName(int type)
{
    if (type < 0 || type > TETRIS_L) return "";
    return PIECE_NAMES[type];
}
