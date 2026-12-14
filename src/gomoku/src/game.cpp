#include "game.h"

namespace {

const int kDirX[4] = {1, 0, 1, 1};
const int kDirY[4] = {0, 1, 1, -1};

/* A five-cell window with no opponent stone is worth more the more of our
   stones it already holds. Five is a completed line. */
const int kWindowScore[6] = {0, 2, 14, 90, 900, 200000};

char cellChar(const Game *g, int x, int y, int color)
{
    if (x < 0 || y < 0 || x >= BOARD_N || y >= BOARD_N) return 'O';
    int v = g->board[y][x];
    if (v == CELL_EMPTY) return '_';
    return v == color ? 'X' : 'O';
}

/* Score playing (x, y) for `color`: every five-cell window through the point
   that stays free of opponent stones adds its pattern value. */
int pointScore(const Game *g, int x, int y, int color, bool *wins)
{
    bool win = false;
    int total = 0;
    for (int d = 0; d < 4; ++d) {
        const int dx = kDirX[d];
        const int dy = kDirY[d];
        for (int start = -4; start <= 0; ++start) {
            int own = 0;
            bool blocked = false;
            for (int k = 0; k < 5; ++k) {
                int cx = x + (start + k) * dx;
                int cy = y + (start + k) * dy;
                char c;
                if (cx == x && cy == y) {
                    c = 'X';
                } else {
                    c = cellChar(g, cx, cy, color);
                }
                if (c == 'O') {
                    blocked = true;
                    break;
                }
                if (c == 'X') ++own;
            }
            if (blocked) continue;
            total += kWindowScore[own];
            if (own == 5) win = true;
        }
    }
    if (wins) *wins = win;
    return total;
}

unsigned nextRand(Game *g)
{
    unsigned x = g->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x ? x : 0x9e3779b9u;
    return g->rng;
}

int randRange(Game *g, int n)
{
    return n > 0 ? (int)(nextRand(g) % (unsigned)n) : 0;
}

bool nearbyStone(const Game *g, int x, int y)
{
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            if (dx == 0 && dy == 0) continue;
            int nx = x + dx;
            int ny = y + dy;
            if (nx < 0 || ny < 0 || nx >= BOARD_N || ny >= BOARD_N) continue;
            if (g->board[ny][nx] != CELL_EMPTY) return true;
        }
    }
    return false;
}

bool checkWin(Game *g, int x, int y, int color)
{
    for (int d = 0; d < 4; ++d) {
        const int dx = kDirX[d];
        const int dy = kDirY[d];
        int sx = x, sy = y, ex = x, ey = y;
        int count = 1;

        for (int k = 1; k < BOARD_N; ++k) {
            int nx = x + dx * k;
            int ny = y + dy * k;
            if (nx < 0 || ny < 0 || nx >= BOARD_N || ny >= BOARD_N) break;
            if (g->board[ny][nx] != color) break;
            ex = nx;
            ey = ny;
            ++count;
        }
        for (int k = 1; k < BOARD_N; ++k) {
            int nx = x - dx * k;
            int ny = y - dy * k;
            if (nx < 0 || ny < 0 || nx >= BOARD_N || ny >= BOARD_N) break;
            if (g->board[ny][nx] != color) break;
            sx = nx;
            sy = ny;
            ++count;
        }
        if (count >= 5) {
            g->winX1 = sx;
            g->winY1 = sy;
            g->winX2 = ex;
            g->winY2 = ey;
            return true;
        }
    }
    return false;
}

/* Places a stone for the side whose turn it is, with no menu/AI guards. */
bool doPlace(Game *g, int x, int y)
{
    int color = g->turn;
    g->board[y][x] = color;
    g->history[g->moveCount].x = x;
    g->history[g->moveCount].y = y;
    g->history[g->moveCount].player = color;
    ++g->moveCount;

    g->lastX = x;
    g->lastY = y;
    g->placeX = x;
    g->placeY = y;
    g->placeAnim = 240;
    g->hintTimer = 0;
    g->cursorX = x;
    g->cursorY = y;
    g->sfx = SFX_PLACE;

    if (checkWin(g, x, y, color)) {
        g->winner = color;
        g->phase = PHASE_OVER;
        g->sfx = SFX_WIN;
        return true;
    }
    if (g->moveCount >= BOARD_CELLS) {
        g->winner = CELL_DRAW;
        g->phase = PHASE_OVER;
        return true;
    }

    g->turn = 3 - color;
    if (g->mode == MODE_SINGLE && g->turn == CELL_WHITE) {
        g->aiDelay = 300 + randRange(g, 240);
        g->thinkMs = 0;
    }
    return true;
}

struct Candidate {
    int x, y;
    int attack, defense;
    bool winAttack, winDefense;
};

} // namespace

void gameInit(Game *g, unsigned seed)
{
    g->phase = PHASE_MENU;
    g->mode = MODE_SINGLE;
    g->difficulty = DIFF_NORMAL;
    g->menuIndex = 0;
    g->menuDifficulty = DIFF_NORMAL;
    g->pauseIndex = 0;
    g->pulseMs = 0;
    g->sfx = SFX_NONE;
    g->rng = seed ? seed : 0x1234567u;
    gameResetBoard(g);
}

void gameResetBoard(Game *g)
{
    for (int y = 0; y < BOARD_N; ++y) {
        for (int x = 0; x < BOARD_N; ++x) g->board[y][x] = CELL_EMPTY;
    }
    g->moveCount = 0;
    g->turn = CELL_BLACK;
    g->winner = 0;
    g->winX1 = g->winY1 = g->winX2 = g->winY2 = 0;
    g->cursorX = BOARD_N / 2;
    g->cursorY = BOARD_N / 2;
    g->lastX = -1;
    g->lastY = -1;
    g->hintX = -1;
    g->hintY = -1;
    g->hintTimer = 0;
    g->placeX = -1;
    g->placeY = -1;
    g->placeAnim = 0;
    g->aiDelay = 0;
    g->thinkMs = 0;
}

void gameStartMatch(Game *g)
{
    g->mode = g->menuIndex == 0 ? MODE_SINGLE : MODE_VERSUS;
    g->difficulty = g->menuDifficulty;
    gameResetBoard(g);
    g->phase = PHASE_PLAY;
    g->sfx = SFX_PLACE;
}

void gameRestart(Game *g)
{
    gameResetBoard(g);
    g->phase = PHASE_PLAY;
    g->pauseIndex = PAUSE_RESUME;
    g->sfx = SFX_PLACE;
}

void gameUpdate(Game *g, int dtMs)
{
    if (dtMs <= 0) return;
    g->pulseMs += dtMs;
    if (g->pulseMs > 1000000) g->pulseMs -= 1000000;
    if (g->hintTimer > 0) {
        g->hintTimer -= dtMs;
        if (g->hintTimer < 0) g->hintTimer = 0;
    }
    if (g->placeAnim > 0) {
        g->placeAnim -= dtMs;
        if (g->placeAnim < 0) g->placeAnim = 0;
    }

    if (g->phase == PHASE_PLAY && g->mode == MODE_SINGLE &&
        g->turn == CELL_WHITE && g->winner == 0) {
        g->thinkMs += dtMs;
        if (g->aiDelay > 0) {
            g->aiDelay -= dtMs;
            if (g->aiDelay <= 0) {
                g->aiDelay = 0;
                gamePlayAiMove(g);
            }
        }
    }
}

bool gamePlaceStone(Game *g, int x, int y)
{
    if (g->phase != PHASE_PLAY || g->winner != 0) return false;
    if (x < 0 || y < 0 || x >= BOARD_N || y >= BOARD_N) return false;
    if (g->board[y][x] != CELL_EMPTY) {
        g->sfx = SFX_BAD;
        return false;
    }
    if (g->mode == MODE_SINGLE && g->turn != CELL_BLACK) return false;
    return doPlace(g, x, y);
}

void gamePlayAiMove(Game *g)
{
    if (g->phase != PHASE_PLAY || g->winner != 0) return;
    if (g->mode != MODE_SINGLE || g->turn != CELL_WHITE) return;
    int index = gameAiChooseMove(g, g->difficulty);
    if (index < 0) return;
    int x = index % BOARD_N;
    int y = index / BOARD_N;
    if (g->board[y][x] != CELL_EMPTY) return;
    doPlace(g, x, y);
}

void gameUndo(Game *g)
{
    if (g->phase == PHASE_MENU || g->phase == PHASE_PAUSE) return;
    if (g->moveCount <= 0) return;

    int remove = 1;
    if (g->mode == MODE_SINGLE) {
        /* Take back the AI reply together with the player's stone so the
           player is on move again. */
        if (g->history[g->moveCount - 1].player == CELL_WHITE && g->moveCount >= 2) {
            remove = 2;
        }
    }
    for (int i = 0; i < remove && g->moveCount > 0; ++i) {
        --g->moveCount;
        Move *m = &g->history[g->moveCount];
        if (g->board[m->y][m->x] == m->player) g->board[m->y][m->x] = CELL_EMPTY;
    }

    g->winner = 0;
    g->winX1 = g->winY1 = g->winX2 = g->winY2 = 0;
    g->phase = PHASE_PLAY;
    g->turn = (g->moveCount % 2 == 0) ? CELL_BLACK : CELL_WHITE;
    g->aiDelay = 0;
    g->thinkMs = 0;
    g->hintTimer = 0;
    g->placeAnim = 0;
    if (g->moveCount > 0) {
        const Move *m = &g->history[g->moveCount - 1];
        g->lastX = m->x;
        g->lastY = m->y;
        g->cursorX = m->x;
        g->cursorY = m->y;
    } else {
        g->lastX = -1;
        g->lastY = -1;
    }
    g->sfx = SFX_UNDO;

    if (g->mode == MODE_SINGLE && g->turn == CELL_WHITE) {
        g->aiDelay = 300 + randRange(g, 200);
    }
}

void gameMoveCursor(Game *g, int dx, int dy)
{
    g->cursorX += dx;
    g->cursorY += dy;
    if (g->cursorX < 0) g->cursorX = 0;
    if (g->cursorY < 0) g->cursorY = 0;
    if (g->cursorX >= BOARD_N) g->cursorX = BOARD_N - 1;
    if (g->cursorY >= BOARD_N) g->cursorY = BOARD_N - 1;
}

void gameRequestHint(Game *g)
{
    if (g->phase != PHASE_PLAY || g->winner != 0) return;
    if (g->mode == MODE_SINGLE && g->turn != CELL_BLACK) return;
    int index = gameAiChooseMove(g, DIFF_HARD);
    if (index < 0) return;
    g->hintX = index % BOARD_N;
    g->hintY = index / BOARD_N;
    g->hintTimer = 4000;
    g->sfx = SFX_HINT;
}

int gameStoneAt(const Game *g, int x, int y)
{
    if (x < 0 || y < 0 || x >= BOARD_N || y >= BOARD_N) return CELL_EMPTY;
    return g->board[y][x];
}

bool gameHumanTurn(const Game *g)
{
    if (g->phase != PHASE_PLAY || g->winner != 0) return false;
    if (g->mode == MODE_SINGLE) return g->turn == CELL_BLACK;
    return true;
}

bool gameAiTurnPending(const Game *g)
{
    return g->phase == PHASE_PLAY && g->mode == MODE_SINGLE &&
           g->turn == CELL_WHITE && g->winner == 0;
}

const char *gameModeName(int mode)
{
    return mode == MODE_SINGLE ? "单人模式" : "双人模式";
}

const char *gameDifficultyName(int difficulty)
{
    switch (difficulty) {
    case DIFF_EASY: return "简单";
    case DIFF_HARD: return "困难";
    default: return "普通";
    }
}

int gameAiChooseMove(Game *g, int difficulty)
{
    const int color = g->turn;
    const int opp = 3 - color;

    Candidate cand[BOARD_CELLS];
    int n = 0;
    for (int y = 0; y < BOARD_N; ++y) {
        for (int x = 0; x < BOARD_N; ++x) {
            if (g->board[y][x] != CELL_EMPTY) continue;
            if (!nearbyStone(g, x, y)) continue;
            Candidate &c = cand[n++];
            c.x = x;
            c.y = y;
            c.attack = pointScore(g, x, y, color, &c.winAttack);
            c.defense = pointScore(g, x, y, opp, &c.winDefense);
        }
    }

    if (n == 0) {
        if (g->board[BOARD_N / 2][BOARD_N / 2] == CELL_EMPTY) {
            return (BOARD_N / 2) * BOARD_N + BOARD_N / 2;
        }
        for (int y = 0; y < BOARD_N; ++y) {
            for (int x = 0; x < BOARD_N; ++x) {
                if (g->board[y][x] == CELL_EMPTY) return y * BOARD_N + x;
            }
        }
        return -1;
    }

    /* Never miss a win, never miss a block. Every difficulty does this, the
       difficulty only changes how well it builds its own shapes. */
    int bestWin = -1;
    for (int i = 0; i < n; ++i) {
        if (!cand[i].winAttack) continue;
        if (bestWin < 0 || cand[i].attack > cand[bestWin].attack) bestWin = i;
    }
    if (bestWin >= 0) return cand[bestWin].y * BOARD_N + cand[bestWin].x;

    int bestBlock = -1;
    for (int i = 0; i < n; ++i) {
        if (!cand[i].winDefense) continue;
        if (bestBlock < 0 || cand[i].defense > cand[bestBlock].defense) bestBlock = i;
    }
    if (bestBlock >= 0) return cand[bestBlock].y * BOARD_N + cand[bestBlock].x;

    double defenseScale = 0.85;
    if (difficulty == DIFF_EASY) defenseScale = 0.45;
    if (difficulty == DIFF_HARD) defenseScale = 1.0;

    double score[BOARD_CELLS];
    for (int i = 0; i < n; ++i) {
        double s = cand[i].attack + cand[i].defense * defenseScale;
        int centreDist = (cand[i].x - BOARD_N / 2 < 0 ? BOARD_N / 2 - cand[i].x
                                                     : cand[i].x - BOARD_N / 2) +
                         (cand[i].y - BOARD_N / 2 < 0 ? BOARD_N / 2 - cand[i].y
                                                     : cand[i].y - BOARD_N / 2);
        s += (14 - centreDist) * 0.6;
        if (difficulty == DIFF_EASY) {
            s *= 0.55 + randRange(g, 900) / 1000.0;
        } else {
            s *= 0.97 + randRange(g, 60) / 1000.0;
        }
        score[i] = s;
    }

    if (difficulty == DIFF_HARD) {
        /* Look one reply ahead: prefer moves that leave the opponent with the
           weakest follow-up. */
        int top[8];
        int topCount = 0;
        for (int place = 0; place < 8; ++place) {
            int best = -1;
            for (int i = 0; i < n; ++i) {
                bool used = false;
                for (int k = 0; k < topCount; ++k) {
                    if (top[k] == i) { used = true; break; }
                }
                if (used) continue;
                if (best < 0 || score[i] > score[best]) best = i;
            }
            if (best < 0) break;
            top[topCount++] = best;
        }

        int winner = top[0];
        double winnerScore = -1e18;
        for (int k = 0; k < topCount; ++k) {
            int i = top[k];
            g->board[cand[i].y][cand[i].x] = color;
            double oppBest = 0.0;
            for (int j = 0; j < n; ++j) {
                if (g->board[cand[j].y][cand[j].x] != CELL_EMPTY) continue;
                bool oppWins = false;
                int att = pointScore(g, cand[j].x, cand[j].y, opp, &oppWins);
                int def = pointScore(g, cand[j].x, cand[j].y, color, nullptr);
                double v = att + def * 0.7;
                if (oppWins) v += 200000.0;
                if (v > oppBest) oppBest = v;
            }
            g->board[cand[i].y][cand[i].x] = CELL_EMPTY;
            double final = score[i] - oppBest * 0.9;
            if (final > winnerScore) {
                winnerScore = final;
                winner = i;
            }
        }
        return cand[winner].y * BOARD_N + cand[winner].x;
    }

    int best = 0;
    for (int i = 1; i < n; ++i) {
        if (score[i] > score[best]) best = i;
    }
    if (difficulty == DIFF_EASY && n > 2) {
        /* A little looseness so easy games are not a wall of perfect replies. */
        int alt = best;
        for (int i = 0; i < n; ++i) {
            if (i == best) continue;
            if (score[i] > score[alt] * 0.72 || alt == best) {
                if (randRange(g, 100) < 35) alt = i;
            }
        }
        if (alt != best && randRange(g, 100) < 40) best = alt;
    }
    return cand[best].y * BOARD_N + cand[best].x;
}
