#ifndef R36S_BILLIARDS_H
#define R36S_BILLIARDS_H

#include <cstdint>

#define TABLE_LEN 2.24
#define TABLE_WIDTH 1.12
#define BALL_RADIUS 0.0286
#define POCKET_RADIUS 0.060
#define BALL_COUNT 22
#define POCKET_COUNT 6

struct Vec2 {
    double x;
    double y;
};

struct Ball {
    Vec2 p;
    Vec2 v;
    int num;
    int points;   /* snooker value: 1 for a red, 2..7 for colours */
    bool pocketed;
    bool stripe;
    uint32_t color;
};

enum GamePhase {
    PHASE_MENU = 0,
    PHASE_AIM,
    PHASE_ROLL,
    PHASE_OVER
};

enum GameMode {
    MODE_CPU = 0,
    MODE_VERSUS = 1
};

enum TableType {
    TABLE_US = 0,
    TABLE_SMALL = 1,
    TABLE_SNOOKER = 2,
    TABLE_TYPE_COUNT = 3
};

enum RuleSet {
    RULES_8BALL = 0,
    RULES_9BALL = 1,
    RULES_SNOOKER = 2
};

struct Game {
    Ball balls[BALL_COUNT];
    GamePhase phase;
    GameMode mode;
    int tableType;
    int rules;
    int score[2];
    bool snookerColorNext;
    double tableLen;
    double tableWidth;
    double pocketRadius;
    int turn;
    int winner;
    bool firstShot;
    double aim;
    double power;
    int menuIndex;
    bool paused;
    int pauseIndex;
    bool guideOn;
    bool topView;
    double aiDelay;
    int shotFirstHit;
    int shotTargetNum;
    bool shotTargetRed;
    bool shotOnRed;
    int shotColourValue;
    bool shotScratch;
    int shotPocketed[BALL_COUNT];
    int shotPocketCount;
    bool groupCleared[2];
    char message[64];
    double messageTime;
    uint32_t rng;
    int sfx;
    double strikeTime;
    Vec2 strikeCue;
    double strikeAim;
    double strikePower;
    bool breakBoostApplied;
    bool fastForward;
    double viewYaw;
    double zoom;
    double cueOffsetX;
    double cueOffsetY;
    bool focusView;
    bool numberView;
    bool tutorial;
    int tutorialStep;
    double tutorialTimer;
};

void gameInit(Game *g, GameMode mode, uint32_t seed);
void gameInitWithTable(Game *g, GameMode mode, uint32_t seed, int tableType);
void gameStartTutorial(Game *g, int tableType);
void gameTutorialAdvance(Game *g);
void gameTutorialExit(Game *g);
void gameSetTableType(Game *g, int tableType);
const char *gameTableName(int tableType);
void gameSetMessage(Game *g, const char *text, double seconds);
void gameAimBy(Game *g, double radians);
void gamePowerBy(Game *g, double amount);
void gameShoot(Game *g);
void gameAutoShot(Game *g);
void gameStep(Game *g, double dt);
void gamePlaceCueBall(Game *g, Vec2 p);
void gameSetCueOffset(Game *g, double x, double y);
void gameComputeAim(const Game *g, Vec2 *contact, Vec2 *ghost,
                    Vec2 *targetDir, int *targetNum, bool *ballHit);
void gamePocketPos(const Game *g, int index, Vec2 *out);
const char *gameTurnLabel(const Game *g);
int gameGroupRemaining(const Game *g, int player);
bool gameIsTarget(const Game *g, int player, int num);
int gameBallIndexByNumber(const Game *g, int num);
int gameLowestBall(const Game *g);
int gameRedsRemaining(const Game *g);
int gameSnookerOnValue(const Game *g);

#endif
