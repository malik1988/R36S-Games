#ifndef POKER_SJ_H
#define POKER_SJ_H

#include "cards.h"

#define SJ_MAX_HAND 34

enum SjPhase {
    SJ_DECLARE = 0,
    SJ_BURY = 1,
    SJ_PLAY = 2,
    SJ_TRICK_HOLD = 3,
    SJ_OVER = 4
};

struct Sj {
    Card hands[4][SJ_MAX_HAND];
    int counts[4];
    Card bottom[8];
    int bottomCount;

    int teamLevel[2];   /* team 0 = seats 0 and 2, team 1 = seats 1 and 3 */
    int dealerSeat;
    int levelRank;      /* rank of the dealer team's level */
    int trumpSuit;      /* 0..3, 4 = no trump, -1 = not declared */
    int declarerSeat;
    int declareStep;

    int phase;
    int turn;
    int leader;
    Card trick[4];
    unsigned char played[4];
    int trickPoints;
    int defensePoints;
    int tricksPlayed;
    int trickWinner;
    int holdTimer;

    int cursor;
    unsigned char selected[SJ_MAX_HAND];
    int selectedCount;
    int aiTimer;

    int declCursor;
    int declOptions[5]; /* 0..3 suits, -1 = pass */
    int declOptionCount;
    int declCurrentSeat;

    char message[96];
    int messageTimer;
    int sfx;

    int lastWinTeam;
    int lastDelta;
    int lastPoints;
    int matchOver;
    int winnerTeam;
    int revealBottom;

    unsigned rng;
    int roundNo;
};

void sjNewMatch(Sj *s, unsigned seed);
void sjNewRound(Sj *s);
void sjUpdate(Sj *s, int dtMs);

bool sjIsTrump(const Sj *s, Card c);
int sjTrumpValue(const Sj *s, Card c);
bool sjCardBetter(const Sj *s, Card a, Card b);
int sjCardPoints(Card c);
int sjTeamOf(int seat);
int sjLedCategory(const Sj *s); /* -1 no lead, 4 trump, 0..3 suit */

bool sjLegalCard(const Sj *s, int seat, int handIndex);
void sjMoveCursor(Sj *s, int delta);
void sjJumpCursor(Sj *s, int delta);
bool sjPlayHumanCard(Sj *s);
void sjHint(Sj *s);

void sjDeclCursorMove(Sj *s, int dir);
bool sjHumanDeclare(Sj *s);

void sjBuryToggle(Sj *s);
void sjBuryClear(Sj *s);
bool sjBuryConfirm(Sj *s);
bool sjAiBury(Sj *s);

bool sjHumanTurn(const Sj *s);
void sjAiAct(Sj *s);
const char *sjSeatName(int seat);

#endif
