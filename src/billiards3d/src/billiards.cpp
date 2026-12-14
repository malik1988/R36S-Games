#include "billiards.h"

#include <cmath>
#include <cstdio>
#include <cstring>

struct Game;
Vec2 snookerSpot(const Game *g, int points);

namespace {

const double FRICTION = 1.05;
const double CUSHION_RESTITUTION = 0.82;
const double BALL_RESTITUTION = 0.96;
const double STOP_SPEED = 0.035;
const double PI = 3.14159265358979323846;

double length(Vec2 v)
{
    return std::sqrt(v.x * v.x + v.y * v.y);
}

Vec2 normalize(Vec2 v)
{
    double l = length(v);
    if (l < 1e-9) return Vec2{0.0, 0.0};
    return Vec2{v.x / l, v.y / l};
}

double distance(Vec2 a, Vec2 b)
{
    return length(Vec2{a.x - b.x, a.y - b.y});
}

double clamp(double v, double lo, double hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

double effectiveAim(const Game *g)
{
    return g->aim + g->cueOffsetX * 0.05;
}

double effectivePower(const Game *g)
{
    return clamp(g->power * (1.0 - g->cueOffsetY * 0.12), 0.08, 1.0);
}

uint32_t nextRandom(Game *g)
{
    uint32_t x = g->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

double random01(Game *g)
{
    return (double)(nextRandom(g) & 0xffffu) / 65536.0;
}

uint32_t colorForBall(int num, int tableType)
{
    if (tableType == TABLE_SNOOKER) {
        switch (num) {
        case 0:  return 0xF2F1E8u;
        case 1:  case 9:  return 0xC0281Eu;
        case 2:  case 10: return 0xE8C020u;
        case 3:  case 11: return 0x1E7A3Cu;
        case 4:  case 12: return 0x7A4A1Eu;
        case 5:  case 13: return 0x2456C0u;
        case 6:  case 14: return 0xE480A8u;
        case 7:  case 15: return 0x5A1A22u;
        default: return 0x202028u;
        }
    }
    switch (num) {
    case 0:  return 0xF2F1E8u;
    case 1:  case 9:  return 0xF2C83Cu;
    case 2:  case 10: return 0x3A76E0u;
    case 3:  case 11: return 0xDC4444u;
    case 4:  case 12: return 0x9B5BC7u;
    case 5:  case 13: return 0xF08C32u;
    case 6:  case 14: return 0x38A85Cu;
    case 7:  case 15: return 0x9A3546u;
    default: return 0x202028u;
    }
}

void setupBall(Ball *b, int num, double x, double y, int tableType)
{
    b->num = num;
    b->points = 0;
    b->p = Vec2{x, y};
    b->v = Vec2{0.0, 0.0};
    b->pocketed = false;
    b->stripe = num >= 9 && num <= 15;
    b->color = colorForBall(num, tableType);
}

void refreshClearedGroups(Game *g)
{
    for (int player = 0; player < 2; ++player) {
        g->groupCleared[player] = (gameGroupRemaining(g, player) == 0);
    }
}

bool segmentClear(const Game *g, Vec2 a, Vec2 b, int ignoreNum)
{
    Vec2 ab{b.x - a.x, b.y - a.y};
    double len2 = ab.x * ab.x + ab.y * ab.y;
    if (len2 < 1e-9) return true;
    for (int i = 1; i < BALL_COUNT; ++i) {
        const Ball &ball = g->balls[i];
        if (ball.pocketed || ball.num == ignoreNum) continue;
        double t = ((ball.p.x - a.x) * ab.x + (ball.p.y - a.y) * ab.y) / len2;
        t = clamp(t, 0.0, 1.0);
        Vec2 closest{a.x + ab.x * t, a.y + ab.y * t};
        if (distance(closest, ball.p) < 2.0 * BALL_RADIUS * 1.03) return false;
    }
    return true;
}

bool aiBallAllowed(const Game *g, const Ball &b)
{
    if (g->rules == RULES_9BALL) {
        int low = gameLowestBall(g);
        return low != 0 && b.num == low;
    }
    if (g->rules == RULES_SNOOKER) {
        int on = gameSnookerOnValue(g);
        if (on == 0) return b.points == 1;
        if (on < 0) return b.points >= 2;
        return b.points == on;
    }
    return gameIsTarget(g, g->turn, b.num);
}

void chooseAutoShot(Game *g)
{
    if (g->phase != PHASE_AIM) return;
    g->cueOffsetX = 0.0;
    g->cueOffsetY = 0.0;

    if (g->firstShot) {
        g->aim = 0.0 + (random01(g) - 0.5) * 0.02;
        g->power = 1.0;
        gameShoot(g);
        return;
    }

    Vec2 cue = g->balls[0].p;
    double bestScore = 1e9;
    Vec2 bestDir{1.0, 0.0};
    double bestPower = 0.6;
    bool found = false;

    for (int i = 1; i < BALL_COUNT; ++i) {
        const Ball &ball = g->balls[i];
        const int num = ball.num;
        if (ball.pocketed || !aiBallAllowed(g, ball)) continue;
        for (int p = 0; p < POCKET_COUNT; ++p) {
            Vec2 pocket;
            gamePocketPos(g, p, &pocket);
            Vec2 toPocket = normalize(Vec2{pocket.x - ball.p.x, pocket.y - ball.p.y});
            if (length(Vec2{pocket.x - ball.p.x, pocket.y - ball.p.y}) < 1e-6) continue;
            Vec2 ghost{ball.p.x - toPocket.x * 2.0 * BALL_RADIUS,
                       ball.p.y - toPocket.y * 2.0 * BALL_RADIUS};
            if (ghost.x < -g->tableLen / 2 || ghost.x > g->tableLen / 2 ||
                ghost.y < -g->tableWidth / 2 || ghost.y > g->tableWidth / 2) continue;
            if (!segmentClear(g, cue, ghost, num)) continue;
            if (!segmentClear(g, ball.p, pocket, num)) continue;
            Vec2 dir = normalize(Vec2{ghost.x - cue.x, ghost.y - cue.y});
            if (length(Vec2{ghost.x - cue.x, ghost.y - cue.y}) < 1e-6) continue;
            double score = distance(cue, ghost) + distance(ball.p, pocket) * 0.75;
            if (score < bestScore) {
                bestScore = score;
                bestDir = dir;
                bestPower = clamp(0.42 + score * 0.16, 0.42, 0.96);
                found = true;
            }
        }
    }

    if (!found) {
        for (int i = 1; i < BALL_COUNT; ++i) {
            const Ball &ball = g->balls[i];
            if (ball.pocketed || !aiBallAllowed(g, ball)) continue;
            Vec2 dir = normalize(Vec2{ball.p.x - cue.x, ball.p.y - cue.y});
            double d = distance(cue, ball.p);
            if (d < bestScore) {
                bestScore = d;
                bestDir = dir;
                bestPower = clamp(0.4 + d * 0.22, 0.4, 0.85);
                found = true;
            }
        }
    }

    if (found) {
        double error = (random01(g) - 0.5) * 0.03;
        double a = std::atan2(bestDir.y, bestDir.x) + error;
        g->aim = a;
        g->power = bestPower;
    } else {
        g->aim = 0.0;
        g->power = 0.6;
    }
    gameShoot(g);
}


void respotColour(Game *g, Ball &b)
{
    b.pocketed = false;
    b.p = snookerSpot(g, b.points);
    b.v = Vec2{0.0, 0.0};
}

void finishTurn(Game *g, int shooter, bool keepTurn, const char *msg)
{
    if (!keepTurn) g->turn = 1 - shooter;
    g->shotPocketCount = 0;
    g->shotFirstHit = 0;
    g->shotScratch = false;
    g->phase = PHASE_AIM;
    if (g->mode == MODE_CPU && g->turn == 1) {
        g->aiDelay = 0.9;
        gameSetMessage(g, "CPU THINKING...", 0.9);
    } else {
        gameSetMessage(g, msg, 1.8);
    }
}

void resolveNineBall(Game *g)
{
    int shooter = g->turn;
    int nineIdx = gameBallIndexByNumber(g, 9);
    bool ninePotted = false;
    for (int i = 0; i < g->shotPocketCount; ++i) {
        if (g->shotPocketed[i] == 9) ninePotted = true;
    }
    bool legalFirst = g->shotTargetNum != 0 &&
                      g->shotFirstHit == g->shotTargetNum;
    bool foul = g->shotScratch || !legalFirst;

    if (ninePotted && !foul) {
        if (nineIdx > 0) g->balls[nineIdx].pocketed = true;
        g->winner = shooter;
        g->phase = PHASE_OVER;
        g->sfx = (g->mode == MODE_CPU && shooter != 0) ? 5 : 3;
        if (g->mode == MODE_CPU)
            gameSetMessage(g, shooter == 0 ? "YOU WIN!" : "CPU WINS", 10.0);
        else
            gameSetMessage(g, shooter == 0 ? "P1 WINS!" : "P2 WINS!", 10.0);
        return;
    }
    if (ninePotted && foul && nineIdx > 0) {
        Ball &b = g->balls[nineIdx];
        b.pocketed = false;
        b.p = Vec2{g->tableLen * 0.25, 0.0};
        b.v = Vec2{0.0, 0.0};
    }
    if (foul) {
        if (g->shotScratch) gamePlaceCueBall(g, Vec2{-g->tableLen / 4.0, 0.0});
        finishTurn(g, shooter, false,
                   g->shotScratch ? "FOUL - CUE BALL" : "FOUL - WRONG BALL");
    } else if (g->shotPocketCount > 0) {
        finishTurn(g, shooter, true, "GOOD SHOT - SAME TURN");
    } else {
        finishTurn(g, shooter, false, "TURN CHANGED");
    }
}

void resolveSnooker(Game *g)
{
    int shooter = g->turn;
    int firstIdx = gameBallIndexByNumber(g, g->shotFirstHit);
    bool firstRed = firstIdx > 0 && g->balls[firstIdx].points == 1;
    bool firstColour = firstIdx > 0 && g->balls[firstIdx].points >= 2;

    bool legalFirst;
    if (g->shotOnRed) legalFirst = firstRed;
    else if (g->shotColourValue < 0) legalFirst = firstColour;
    else legalFirst = firstIdx > 0 &&
                      g->balls[firstIdx].points == g->shotColourValue;

    bool wrongPotted = false;
    for (int i = 0; i < g->shotPocketCount; ++i) {
        int idx = gameBallIndexByNumber(g, g->shotPocketed[i]);
        if (idx <= 0) continue;
        if (g->balls[idx].points == 1 && !g->shotOnRed) wrongPotted = true;
        if (g->balls[idx].points >= 2 && g->shotOnRed) wrongPotted = true;
    }
    bool foul = g->shotScratch || !legalFirst || wrongPotted;
    bool colourSequence = (g->shotColourValue >= 2);
    int gained = 0;

    if (foul) {
        for (int i = 0; i < g->shotPocketCount; ++i) {
            int idx = gameBallIndexByNumber(g, g->shotPocketed[i]);
            if (idx <= 0) continue;
            if (g->balls[idx].points >= 2) respotColour(g, g->balls[idx]);
        }
        g->snookerColorNext = false;
        if (g->shotScratch) gamePlaceCueBall(g, Vec2{-g->tableLen * 0.30, 0.0});
        finishTurn(g, shooter, false,
                   g->shotScratch ? "FOUL - CUE BALL" : "FOUL - WRONG BALL");
    } else {
        for (int i = 0; i < g->shotPocketCount; ++i) {
            int idx = gameBallIndexByNumber(g, g->shotPocketed[i]);
            if (idx <= 0) continue;
            Ball &b = g->balls[idx];
            if (b.points == 1) {
                gained += 1;
            } else if (b.points >= 2) {
                gained += b.points;
                if (!colourSequence) respotColour(g, b);
            }
        }
        if (gained > 0) {
            g->score[shooter] += gained;
            bool redsLeft = gameRedsRemaining(g) > 0;
            g->snookerColorNext = redsLeft && g->shotOnRed;
            finishTurn(g, shooter, true, "GOOD SHOT - SAME TURN");
        } else {
            g->snookerColorNext = false;
            finishTurn(g, shooter, false, "TURN CHANGED");
        }
    }

    int objects = 0;
    for (int i = 1; i < BALL_COUNT; ++i) {
        if (!g->balls[i].pocketed && g->balls[i].points >= 1) ++objects;
    }
    if (objects == 0) {
        g->winner = (g->score[0] >= g->score[1]) ? 0 : 1;
        g->phase = PHASE_OVER;
        g->sfx = (g->mode == MODE_CPU && g->winner != 0) ? 5 : 3;
        if (g->mode == MODE_CPU)
            gameSetMessage(g, g->winner == 0 ? "YOU WIN!" : "CPU WINS", 10.0);
        else
            gameSetMessage(g, g->winner == 0 ? "P1 WINS!" : "P2 WINS!", 10.0);
    }
}

void resolveShot(Game *g)
{
    if (g->tutorial) {
        if (g->rules == RULES_SNOOKER && g->tutorialStep >= 6) {
            int gained = 0;
            for (int i = 0; i < g->shotPocketCount; ++i) {
                int idx = gameBallIndexByNumber(g, g->shotPocketed[i]);
                if (idx <= 0) continue;
                Ball &b = g->balls[idx];
                if (b.points == 1 && g->shotOnRed) {
                    gained += 1;
                } else if (b.points >= 2 && !g->shotOnRed) {
                    gained += b.points;
                    respotColour(g, b);
                }
            }
            if (gained > 0) {
                g->score[0] += gained;
                g->snookerColorNext = g->shotOnRed && gameRedsRemaining(g) > 0;
                gameSetMessage(g, g->shotOnRed ? "RED +1 - NOW A COLOUR"
                                               : "COLOUR POTTED - IT RESPOTS",
                               9999.0);
            }
        }
        /* The demo keeps the table state; just settle back into aiming so the
           player can press A for the next step. */
        if (g->shotScratch) {
            gamePlaceCueBall(g, Vec2{-g->tableLen / 4.0, 0.0});
        }
        g->shotPocketCount = 0;
        g->shotFirstHit = 0;
        g->shotScratch = false;
        g->tutorialTimer = 0.0;
        g->phase = PHASE_AIM;
        return;
    }
    if (g->rules == RULES_9BALL) {
        resolveNineBall(g);
        return;
    }
    if (g->rules == RULES_SNOOKER) {
        resolveSnooker(g);
        return;
    }
    int shooter = g->turn;
    bool eightPotted = false;
    for (int i = 0; i < g->shotPocketCount; ++i) {
        if (g->shotPocketed[i] == 8) eightPotted = true;
    }

    if (eightPotted) {
        bool legal = g->groupCleared[shooter] && !g->shotScratch;
        g->winner = legal ? shooter : 1 - shooter;
        g->phase = PHASE_OVER;
        g->sfx = (g->mode == MODE_CPU && g->winner != 0) ? 5 : 3;
        if (g->mode == MODE_CPU) {
            gameSetMessage(g, (g->winner == 0) ? "YOU WIN!" : "CPU WINS", 10.0);
        } else {
            gameSetMessage(g, (g->winner == 0) ? "P1 WINS!" : "P2 WINS!", 10.0);
        }
        return;
    }

    bool badFirst = (g->shotFirstHit == 0);
    if (g->shotFirstHit != 0 && !gameIsTarget(g, shooter, g->shotFirstHit)) badFirst = true;

    bool pottedOwn = false;
    for (int i = 0; i < g->shotPocketCount; ++i) {
        if (gameIsTarget(g, shooter, g->shotPocketed[i])) pottedOwn = true;
    }

    bool foul = g->shotScratch || badFirst;
    if (foul) {
        gamePlaceCueBall(g, Vec2{-g->tableLen / 4.0, 0.0});
        g->turn = 1 - shooter;
        if (g->shotScratch) gameSetMessage(g, "FOUL - CUE BALL RESPOTTED", 2.5);
        else gameSetMessage(g, "FOUL - WRONG FIRST BALL", 2.5);
    } else if (pottedOwn) {
        gameSetMessage(g, "GOOD SHOT - SAME TURN", 1.8);
    } else {
        g->turn = 1 - shooter;
        gameSetMessage(g, "TURN CHANGED", 1.5);
    }

    g->firstShot = false;
    g->shotPocketCount = 0;
    g->shotFirstHit = 0;
    g->shotScratch = false;
    refreshClearedGroups(g);
    g->phase = PHASE_AIM;
    if (g->mode == MODE_CPU && g->turn == 1) {
        g->aiDelay = 0.9;
        gameSetMessage(g, "CPU THINKING...", 0.9);
    }
}

} // namespace

void gameAutoShot(Game *g)
{
    chooseAutoShot(g);
}

struct TablePreset {
    double len;
    double width;
    double pocket;
    const char *name;
};

const TablePreset kTablePresets[TABLE_TYPE_COUNT] = {
    {2.24, 1.12, 0.060, "8-BALL"},
    {1.86, 0.96, 0.052, "9-BALL"},
    {2.68, 1.34, 0.048, "SNOOKER"}
};

void gameSetTableType(Game *g, int tableType)
{
    if (!g) return;
    if (tableType < 0 || tableType >= TABLE_TYPE_COUNT) tableType = TABLE_US;
    g->tableType = tableType;
    g->rules = (tableType == TABLE_SMALL) ? RULES_9BALL :
               (tableType == TABLE_SNOOKER) ? RULES_SNOOKER : RULES_8BALL;
    g->tableLen = kTablePresets[tableType].len;
    g->tableWidth = kTablePresets[tableType].width;
    g->pocketRadius = kTablePresets[tableType].pocket;
}

const char *gameTableName(int tableType)
{
    if (tableType < 0 || tableType >= TABLE_TYPE_COUNT) return kTablePresets[0].name;
    return kTablePresets[tableType].name;
}

void gamePocketPos(const Game *g, int index, Vec2 *out)
{
    if (!out) return;
    const double l = g->tableLen / 2.0;
    const double w = g->tableWidth / 2.0;
    switch (index) {
    case 0: *out = Vec2{-l, -w}; break;
    case 1: *out = Vec2{-l,  w}; break;
    case 2: *out = Vec2{ l, -w}; break;
    case 3: *out = Vec2{ l,  w}; break;
    case 4: *out = Vec2{ 0, -w}; break;
    default: *out = Vec2{0, w}; break;
    }
}

bool gameIsTarget(const Game *g, int player, int num)
{
    if (num <= 0 || num >= BALL_COUNT) return false;
    if (num == 8) return g->groupCleared[player];
    return player == 0 ? (num >= 1 && num <= 7) : (num >= 9 && num <= 15);
}

int gameGroupRemaining(const Game *g, int player)
{
    int n = 0;
    for (int i = 1; i < BALL_COUNT; ++i) {
        const Ball &b = g->balls[i];
        if (b.pocketed || b.num == 8) continue;
        bool mine = player == 0 ? (b.num <= 7) : (b.num >= 9);
        if (mine) ++n;
    }
    return n;
}

void setupEightBallRack(Game *g)
{
    setupBall(&g->balls[0], 0, -g->tableLen / 4.0, 0.0, g->tableType);
    static const int rack[15] = {1, 9, 2, 10, 8, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15};
    const double rowGap = 2.0 * BALL_RADIUS * 0.88;
    int index = 0;
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col <= row; ++col) {
            double x = g->tableLen / 4.0 + row * rowGap;
            double y = (col - row * 0.5) * 2.0 * BALL_RADIUS * 1.01;
            setupBall(&g->balls[1 + index], rack[index], x, y, g->tableType);
            ++index;
        }
    }
}

void setupNineBallRack(Game *g)
{
    setupBall(&g->balls[0], 0, -g->tableLen / 4.0, 0.0, g->tableType);
    static const int order[9] = {1, 2, 3, 4, 9, 5, 6, 7, 8};
    const int counts[5] = {1, 2, 3, 2, 1};
    const double dx = 2.0 * BALL_RADIUS * 0.88;
    const double dy = 2.0 * BALL_RADIUS * 1.01;
    int index = 0;
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col < counts[row]; ++col) {
            double x = g->tableLen / 4.0 + row * dx;
            double y = (col - (counts[row] - 1) * 0.5) * dy;
            setupBall(&g->balls[1 + index], order[index], x, y, g->tableType);
            ++index;
        }
    }
}

Vec2 snookerSpot(const Game *g, int points)
{
    double len = g->tableLen;
    double width = g->tableWidth;
    double baulk = -len * 0.29;
    switch (points) {
    case 2: return Vec2{baulk, width * 0.18};
    case 3: return Vec2{baulk, -width * 0.18};
    case 4: return Vec2{baulk, 0.0};
    case 5: return Vec2{0.0, 0.0};
    case 6: return Vec2{len * 0.28, 0.0};
    default: return Vec2{len * 0.46, 0.0};
    }
}

void setupSnookerRack(Game *g)
{
    double len = g->tableLen;
    setupBall(&g->balls[0], 0, -len * 0.32, 0.0, g->tableType);

    double apexX = len * 0.34;
    const double dx = 2.0 * BALL_RADIUS * 0.90;
    const double dy = 2.0 * BALL_RADIUS * 1.00;
    int index = 1;
    for (int row = 0; row < 5; ++row) {
        for (int col = 0; col <= row; ++col) {
            Ball &b = g->balls[index];
            setupBall(&b, index, apexX + row * dx,
                      (col - row * 0.5) * dy, g->tableType);
            b.points = 1;
            b.stripe = false;
            b.color = 0xC0281Eu;
            ++index;
        }
    }

    struct ColourSpot { int points; uint32_t color; };
    const ColourSpot colours[6] = {
        {2, 0xE8C020u}, {3, 0x1E7A3Cu}, {4, 0x7A4A1Eu},
        {5, 0x2456C0u}, {6, 0xE480A8u}, {7, 0x1A1A22u}
    };
    for (int k = 0; k < 6; ++k) {
        Ball &b = g->balls[16 + k];
        Vec2 spot = snookerSpot(g, colours[k].points);
        setupBall(&b, 16 + k, spot.x, spot.y, g->tableType);
        b.points = colours[k].points;
        b.stripe = false;
        b.color = colours[k].color;
    }
}

void gameInit(Game *g, GameMode mode, uint32_t seed)
{
    gameInitWithTable(g, mode, seed, TABLE_US);
}

void gameInitWithTable(Game *g, GameMode mode, uint32_t seed, int tableType)
{
    std::memset(g, 0, sizeof(*g));
    gameSetTableType(g, tableType);
    g->mode = mode;
    g->turn = 0;
    g->winner = -1;
    g->phase = PHASE_AIM;
    g->firstShot = true;
    g->aim = 0.0;
    g->power = 0.55;
    g->menuIndex = 0;
    g->guideOn = true;
    g->rng = seed ? seed : 0x9E3779B9u;
    g->aiDelay = 0.0;
    g->sfx = 0;
    g->zoom = 1.0;
    g->pauseIndex = 0;
    g->numberView = false;
    g->snookerColorNext = false;

    for (int i = 1; i < BALL_COUNT; ++i) g->balls[i].pocketed = true;
    if (g->rules == RULES_9BALL) {
        setupNineBallRack(g);
    } else if (g->rules == RULES_SNOOKER) {
        setupSnookerRack(g);
    } else {
        setupEightBallRack(g);
    }
    refreshClearedGroups(g);
}

void gameSetMessage(Game *g, const char *text, double seconds)
{
    if (!g || !text) return;
    std::strncpy(g->message, text, sizeof(g->message) - 1);
    g->message[sizeof(g->message) - 1] = '\0';
    g->messageTime = seconds;
}

void gameAimBy(Game *g, double radians)
{
    g->aim += radians;
    if (g->aim > PI) g->aim -= 2.0 * PI;
    if (g->aim < -PI) g->aim += 2.0 * PI;
}

void gamePowerBy(Game *g, double amount)
{
    g->power = clamp(g->power + amount, 0.08, 1.0);
}

void gameShoot(Game *g)
{
    if (g->phase != PHASE_AIM) return;
    Ball &cue = g->balls[0];
    double speed = 0.45 + effectivePower(g) * 4.05;
    double aim = effectiveAim(g);
    cue.v = Vec2{std::cos(aim) * speed, std::sin(aim) * speed};
    g->shotFirstHit = 0;
    g->shotScratch = false;
    g->shotPocketCount = 0;
    g->shotTargetNum = 0;
    g->shotTargetRed = false;
    g->shotOnRed = false;
    g->shotColourValue = 0;
    if (g->rules == RULES_9BALL) {
        g->shotTargetNum = gameLowestBall(g);
    } else if (g->rules == RULES_SNOOKER) {
        int on = gameSnookerOnValue(g);
        g->shotOnRed = (on == 0);
        g->shotColourValue = on;
    }
    g->strikeTime = 0.14;
    g->strikeCue = cue.p;
    g->strikeAim = aim;
    g->strikePower = effectivePower(g);
    g->sfx = 4;
    g->breakBoostApplied = false;
    g->fastForward = false;
    /* Focus is a fine-tune step for this shot only; leave it as soon as the
       cue ball is on its way so the stick goes back to steering the aim. */
    g->focusView = false;
    g->phase = PHASE_ROLL;
    refreshClearedGroups(g);
}

void gamePlaceCueBall(Game *g, Vec2 p)
{
    Ball &cue = g->balls[0];
    cue.v = Vec2{0.0, 0.0};
    cue.pocketed = false;
    p.x = clamp(p.x, -g->tableLen / 2.0 + BALL_RADIUS, g->tableLen / 2.0 - BALL_RADIUS);
    p.y = clamp(p.y, -g->tableWidth / 2.0 + BALL_RADIUS, g->tableWidth / 2.0 - BALL_RADIUS);
    for (int attempt = 0; attempt < 64; ++attempt) {
        bool clear = true;
        for (int i = 1; i < BALL_COUNT; ++i) {
            if (!g->balls[i].pocketed && distance(p, g->balls[i].p) < 2.05 * BALL_RADIUS) {
                clear = false;
                break;
            }
        }
        if (clear) break;
        p.x += BALL_RADIUS * 0.5;
        if (p.x > g->tableLen / 2.0 - BALL_RADIUS) {
            p.x = -g->tableLen / 2.0 + BALL_RADIUS;
            p.y += BALL_RADIUS * 0.5;
        }
    }
    cue.p = p;
}

void gameSetCueOffset(Game *g, double x, double y)
{
    double len = std::sqrt(x * x + y * y);
    if (len > 1.0) {
        x /= len;
        y /= len;
    }
    g->cueOffsetX = x;
    g->cueOffsetY = y;
}

const int TUTORIAL_STEPS = 8;

const char *tutorialText(const Game *g, int step)
{
    switch (step) {
    case 0: return "1/8 WATCH THE CUE STRIKE";
    case 1: return "2/8 AIM: RSTICK OR D-PAD";
    case 2: return "3/8 POWER: L1/R1 ON REAR";
    case 3: return "4/8 FOCUS: R3 + RSTICK";
    case 4: return "5/8 VIEW: Y/SEL 3D/2D";
    case 5: return "6/8 NUMBERS: PRESS X";
    case 6:
        if (g->rules == RULES_9BALL) return "7/8 HIT THE LOWEST BALL";
        if (g->rules == RULES_SNOOKER) return "7/8 A RED SCORES 1 POINT";
        return "7/8 HIT YOUR GROUP FIRST";
    default:
        if (g->rules == RULES_9BALL) return "8/8 POT THE 9 TO WIN";
        if (g->rules == RULES_SNOOKER) return "8/8 A COLOUR SCORES 2-7";
        return "8/8 POT THE 8 BALL LAST";
    }
}

/* One demonstration shot per step. Every step rebuilds the table so the demo
   stays readable, then the timer fires a cue strike for the player to watch. */
void tutorialSetup(Game *g, int step)
{
    gameInitWithTable(g, MODE_CPU, 0x54554Fu + (uint32_t)step * 37u, g->tableType);
    g->tutorial = true;
    g->tutorialStep = step;
    g->tutorialTimer = 0.0;
    g->topView = (step == 4 || step == 5);
    g->numberView = (step == 5);
    g->focusView = (step == 3);
    g->guideOn = (step <= 2 || step >= 6);
    g->turn = 0;

    double len = g->tableLen;
    if (step == 5) {
        g->aim = 0.02;
        g->power = 0.6;
        gameSetMessage(g, tutorialText(g, step), 9999.0);
        return;
    }

    for (int i = 1; i < BALL_COUNT; ++i) g->balls[i].pocketed = true;

    /* Rule lessons pot a ball into the top-right pocket so the message can
       show what the shot is worth. */
    Vec2 pocket;
    gamePocketPos(g, 3, &pocket);
    Vec2 inward = normalize(Vec2{-pocket.x, -pocket.y});
    Vec2 ballPos{pocket.x + inward.x * 0.22, pocket.y + inward.y * 0.22};
    Vec2 cuePos{pocket.x + inward.x * 0.62, pocket.y + inward.y * 0.62};
    int targetNum = 0;

    if (step == 6) {
        if (g->rules == RULES_SNOOKER) {
            targetNum = 1;
        } else if (g->rules == RULES_9BALL) {
            targetNum = 3;
            int nine = gameBallIndexByNumber(g, 9);
            g->balls[nine].pocketed = false;
            g->balls[nine].p = Vec2{-len * 0.10, 0.0};
            g->balls[nine].v = Vec2{0.0, 0.0};
        } else {
            targetNum = 3;
            int other = gameBallIndexByNumber(g, 12);
            g->balls[other].pocketed = false;
            g->balls[other].p = Vec2{-len * 0.10, g->tableWidth * 0.20};
            g->balls[other].v = Vec2{0.0, 0.0};
        }
    } else if (step == 7) {
        if (g->rules == RULES_SNOOKER) {
            /* Keep a red on the table so a colour is on, then pot the blue. */
            g->balls[1].pocketed = false;
            g->balls[1].p = Vec2{-len * 0.15, g->tableWidth * 0.20};
            g->balls[1].v = Vec2{0.0, 0.0};
            targetNum = 19; /* blue */
            g->snookerColorNext = true;
        } else if (g->rules == RULES_9BALL) {
            targetNum = 9;
        } else {
            targetNum = 8;
        }
    }

    if (step >= 6) {
        int idx = gameBallIndexByNumber(g, targetNum);
        Ball &t = g->balls[idx];
        t.pocketed = false;
        t.p = ballPos;
        t.v = Vec2{0.0, 0.0};
        gamePlaceCueBall(g, cuePos);
        g->aim = std::atan2(t.p.y - cuePos.y, t.p.x - cuePos.x);
        g->power = 0.62;
        g->tutorialTimer = 1.6;
    } else {
        Ball &target = g->balls[3];
        target.pocketed = false;
        target.p = Vec2{len * 0.10, (step == 1) ? 0.22 : 0.0};
        target.v = Vec2{0.0, 0.0};
        Vec2 cue{-len * 0.22, 0.0};
        gamePlaceCueBall(g, cue);
        g->aim = std::atan2(target.p.y - cue.y, target.p.x - cue.x);
        g->power = (step == 2) ? 0.95 : 0.6;
        if (step == 3) {
            g->cueOffsetX = 0.6;
            g->cueOffsetY = -0.5;
            g->tutorialTimer = 2.4;
        } else {
            g->tutorialTimer = 1.3;
        }
    }
    gameSetMessage(g, tutorialText(g, step), 9999.0);
}

void gameStartTutorial(Game *g, int tableType)
{
    if (!g) return;
    gameInitWithTable(g, MODE_CPU, 0x5455544Fu, tableType);
    g->tutorial = true;
    g->tutorialStep = 0;
    tutorialSetup(g, 0);
}

void gameTutorialAdvance(Game *g)
{
    if (!g || !g->tutorial) return;
    int next = g->tutorialStep + 1;
    if (next >= TUTORIAL_STEPS) {
        gameTutorialExit(g);
        return;
    }
    tutorialSetup(g, next);
}

void gameTutorialExit(Game *g)
{
    if (!g || !g->tutorial) return;
    int tableType = g->tableType;
    gameInitWithTable(g, MODE_CPU, 0x4D454E55u, tableType);
    g->tutorial = false;
    g->tutorialStep = 0;
    g->tutorialTimer = 0.0;
    g->phase = PHASE_MENU;
    g->menuIndex = 2;
    gameSetMessage(g, "", 0.0);
}

int gameBallIndexByNumber(const Game *g, int num)
{
    if (!g || num <= 0) return -1;
    for (int i = 1; i < BALL_COUNT; ++i) {
        if (g->balls[i].num == num) return i;
    }
    return -1;
}

int gameLowestBall(const Game *g)
{
    int best = 0;
    for (int i = 1; i < BALL_COUNT; ++i) {
        const Ball &b = g->balls[i];
        if (b.pocketed || b.points > 0) continue;
        if (best == 0 || b.num < best) best = b.num;
    }
    return best;
}

int gameRedsRemaining(const Game *g)
{
    int n = 0;
    for (int i = 1; i < BALL_COUNT; ++i) {
        if (!g->balls[i].pocketed && g->balls[i].points == 1) ++n;
    }
    return n;
}

/* 0 = a red is on, -1 = any colour is on, 2..7 = that colour is on. */
int gameSnookerOnValue(const Game *g)
{
    if (g->rules != RULES_SNOOKER) return 0;
    if (gameRedsRemaining(g) > 0) {
        return g->snookerColorNext ? -1 : 0;
    }
    int best = 0;
    for (int i = 1; i < BALL_COUNT; ++i) {
        const Ball &b = g->balls[i];
        if (b.pocketed || b.points < 2) continue;
        if (best == 0 || b.points < best) best = b.points;
    }
    return best;
}

void gameComputeAim(const Game *g, Vec2 *contact, Vec2 *ghost,
                    Vec2 *targetDir, int *targetNum, bool *ballHit)
{
    Vec2 origin = g->balls[0].p;
    double aim = effectiveAim(g);
    Vec2 dir{std::cos(aim), std::sin(aim)};
    double bestT = 1e9;
    int hitNum = 0;
    Vec2 hitCenter{0.0, 0.0};

    for (int i = 1; i < BALL_COUNT; ++i) {
        const Ball &b = g->balls[i];
        if (b.pocketed) continue;
        Vec2 m{origin.x - b.p.x, origin.y - b.p.y};
        double bProj = m.x * dir.x + m.y * dir.y;
        double c = m.x * m.x + m.y * m.y - 4.0 * BALL_RADIUS * BALL_RADIUS;
        double disc = bProj * bProj - c;
        if (disc < 0.0) continue;
        double t = -bProj - std::sqrt(disc);
        if (t < 0.0) t = -bProj + std::sqrt(disc);
        if (t > 0.001 && t < bestT) {
            bestT = t;
            hitNum = b.num;
            hitCenter = b.p;
        }
    }

    double tx = 1e9;
    if (dir.x > 1e-6) tx = (g->tableLen / 2.0 - BALL_RADIUS - origin.x) / dir.x;
    else if (dir.x < -1e-6) tx = (-g->tableLen / 2.0 + BALL_RADIUS - origin.x) / dir.x;
    double ty = 1e9;
    if (dir.y > 1e-6) ty = (g->tableWidth / 2.0 - BALL_RADIUS - origin.y) / dir.y;
    else if (dir.y < -1e-6) ty = (-g->tableWidth / 2.0 + BALL_RADIUS - origin.y) / dir.y;
    double wallT = tx < ty ? tx : ty;

    bool hitBall = (hitNum != 0 && bestT < wallT);
    double t = hitBall ? bestT : wallT;
    if (t < 0.0 || t > 100.0) t = 0.0;
    Vec2 contactPoint{origin.x + dir.x * t, origin.y + dir.y * t};

    if (contact) *contact = contactPoint;
    if (ghost) *ghost = contactPoint;
    if (targetNum) *targetNum = hitNum;
    if (ballHit) *ballHit = hitBall;
    if (targetDir) {
        if (hitBall) {
            *targetDir = normalize(Vec2{hitCenter.x - contactPoint.x,
                                        hitCenter.y - contactPoint.y});
        } else {
            *targetDir = dir;
        }
    }
}

void gameStep(Game *g, double dt)
{
    if (g->messageTime > 0.0) {
        g->messageTime -= dt;
        if (g->messageTime < 0.0) g->messageTime = 0.0;
    }

    if (g->strikeTime > 0.0) {
        g->strikeTime -= dt;
        if (g->strikeTime < 0.0) g->strikeTime = 0.0;
    }

    if (g->phase == PHASE_MENU || g->phase == PHASE_OVER || g->paused) return;

    if (g->phase == PHASE_AIM) {
        if (g->tutorial) {
            if (g->tutorialTimer > 0.0) {
                g->tutorialTimer -= dt;
                if (g->tutorialTimer <= 0.0) {
                    g->tutorialTimer = 0.0;
                    gameShoot(g);
                }
            }
            return;
        }
        if (g->mode == MODE_CPU && g->turn == 1 && g->aiDelay > 0.0) {
            g->aiDelay -= dt;
            if (g->aiDelay <= 0.0) chooseAutoShot(g);
        }
        return;
    }

    const double halfL = g->tableLen / 2.0 - BALL_RADIUS;
    const double halfW = g->tableWidth / 2.0 - BALL_RADIUS;

    for (int i = 0; i < BALL_COUNT; ++i) {
        Ball &b = g->balls[i];
        if (b.pocketed) continue;
        double speed = length(b.v);
        if (speed <= STOP_SPEED) {
            b.v = Vec2{0.0, 0.0};
            continue;
        }
        b.p.x += b.v.x * dt;
        b.p.y += b.v.y * dt;

        for (int p = 0; p < POCKET_COUNT; ++p) {
            Vec2 pocket;
            gamePocketPos(g, p, &pocket);
            if (distance(b.p, pocket) < g->pocketRadius * 0.9) {
                b.pocketed = true;
                b.v = Vec2{0.0, 0.0};
                if (b.num == 0) g->shotScratch = true;
                else if (g->shotPocketCount < BALL_COUNT) {
                    g->shotPocketed[g->shotPocketCount++] = b.num;
                }
                g->sfx = 2;
                break;
            }
        }
        if (b.pocketed) continue;

        if (b.p.x < -halfL) {
            b.p.x = -halfL;
            b.v.x = std::fabs(b.v.x) * CUSHION_RESTITUTION;
            g->sfx = 6;
        } else if (b.p.x > halfL) {
            b.p.x = halfL;
            b.v.x = -std::fabs(b.v.x) * CUSHION_RESTITUTION;
            g->sfx = 6;
        }
        if (b.p.y < -halfW) {
            b.p.y = -halfW;
            b.v.y = std::fabs(b.v.y) * CUSHION_RESTITUTION;
            g->sfx = 6;
        } else if (b.p.y > halfW) {
            b.p.y = halfW;
            b.v.y = -std::fabs(b.v.y) * CUSHION_RESTITUTION;
            g->sfx = 6;
        }

        speed = length(b.v);
        double nextSpeed = speed - FRICTION * dt;
        if (nextSpeed <= STOP_SPEED) {
            b.v = Vec2{0.0, 0.0};
        } else {
            b.v.x *= nextSpeed / speed;
            b.v.y *= nextSpeed / speed;
        }
    }

    /* Several solver passes let a tight rack transfer momentum through all
       rows instead of only the first ball that happens to be visited. */
    bool boostBreak = false;
    for (int iter = 0; iter < 4; ++iter) {
        for (int i = 0; i < BALL_COUNT; ++i) {
            Ball &a = g->balls[i];
            if (a.pocketed) continue;
            for (int j = i + 1; j < BALL_COUNT; ++j) {
                Ball &b = g->balls[j];
                if (b.pocketed) continue;
                Vec2 delta{b.p.x - a.p.x, b.p.y - a.p.y};
                double d = length(delta);
                double minD = 2.0 * BALL_RADIUS;
                if (d >= minD || d < 1e-9) continue;
                Vec2 n{delta.x / d, delta.y / d};
                double overlap = minD - d;
                a.p.x -= n.x * overlap * 0.5;
                a.p.y -= n.y * overlap * 0.5;
                b.p.x += n.x * overlap * 0.5;
                b.p.y += n.y * overlap * 0.5;

                double rel = (b.v.x - a.v.x) * n.x + (b.v.y - a.v.y) * n.y;
                if (rel >= 0.0) continue;
                double impulse = -(1.0 + BALL_RESTITUTION) * rel * 0.5;
                a.v.x -= n.x * impulse;
                a.v.y -= n.y * impulse;
                b.v.x += n.x * impulse;
                b.v.y += n.y * impulse;
                g->sfx = 1;
                if (g->shotFirstHit == 0) {
                    if (a.num == 0) g->shotFirstHit = b.num;
                    else if (b.num == 0) g->shotFirstHit = a.num;
                    if (g->shotFirstHit != 0 && g->firstShot) boostBreak = true;
                }
            }
        }
    }

    if (boostBreak && !g->breakBoostApplied && g->strikePower > 0.25) {
        g->breakBoostApplied = true;
        Vec2 rackCenter{g->tableLen * 0.25 + 0.10, 0.0};
        double scale = (g->strikePower - 0.25) * 1.45;
        for (int i = 1; i < BALL_COUNT; ++i) {
            Ball &b = g->balls[i];
            if (b.pocketed) continue;
            Vec2 away = normalize(Vec2{b.p.x - rackCenter.x, b.p.y - rackCenter.y});
            double jitter = 0.75 + 0.5 * random01(g);
            b.v.x += away.x * scale * jitter;
            b.v.y += away.y * scale * jitter;
        }
    }

    bool moving = false;
    for (int i = 0; i < BALL_COUNT; ++i) {
        if (!g->balls[i].pocketed && length(g->balls[i].v) > STOP_SPEED) {
            moving = true;
            break;
        }
    }
    if (!moving) resolveShot(g);
}

const char *gameTurnLabel(const Game *g)
{
    static char scoreLine[48];
    if (g->rules == RULES_9BALL) {
        if (g->mode == MODE_CPU) return g->turn == 0 ? "YOU - 9 BALL" : "CPU - 9 BALL";
        return g->turn == 0 ? "P1 - 9 BALL" : "P2 - 9 BALL";
    }
    if (g->rules == RULES_SNOOKER) {
        std::snprintf(scoreLine, sizeof(scoreLine), "%sP1 %d : %d P2%s",
                      g->turn == 0 ? "*" : "", g->score[0], g->score[1],
                      g->turn == 1 ? "*" : "");
        return scoreLine;
    }
    if (g->mode == MODE_CPU) {
        if (g->turn == 0) return "YOU - SOLIDS";
        return "CPU - STRIPES";
    }
    if (g->turn == 0) return "P1 - SOLIDS";
    return "P2 - STRIPES";
}
