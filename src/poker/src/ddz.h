#ifndef POKER_DDZ_H
#define POKER_DDZ_H

#include "cards.h"
#include "combo.h"

#define DDZ_MAX_HAND 20

struct DdzPlay {
    Card cards[DDZ_MAX_HAND];
    int n;
    Combo combo;
};

enum DdzPhase {
    DDZ_BID = 0,
    DDZ_PLAY = 1,
    DDZ_OVER = 2,
    DDZ_REDEAL = 3
};

struct Ddz {
    Card hands[3][DDZ_MAX_HAND];
    int counts[3];
    Card bottom[3];

    int phase;
    int landlord;
    int roundNo;

    int bidTurn;
    int bidsMade;
    int highestBid;
    int highestBidder;
    int bidCursor;

    int turn;
    DdzPlay last;
    DdzPlay seatPlay[3];
    int lastOwner;
    int passCount;
    int action[3];      /* 0 none, 1 played, 2 passed */

    int bidValue;
    int multiplier;
    int bombs;
    int spring;         /* 1 spring, 2 anti-spring */
    int winner;
    int humanWin;
    int points;
    int score;

    int cursor;
    unsigned char selected[DDZ_MAX_HAND];
    int selectedCount;

    int aiTimer;
    int redealTimer;
    char message[96];
    int messageTimer;
    int sfx;

    int farmerPlayed;
    int landlordPlays;
    int cardsPlayed;
    int aiErrors;

    unsigned rng;
};

void ddzNewMatch(Ddz *d, unsigned seed);
void ddzNewRound(Ddz *d);
void ddzUpdate(Ddz *d, int dtMs);

bool ddzBid(Ddz *d, int seat, int bid);
int ddzAiBidValue(const Ddz *d, int seat);
void ddzBidCursorMove(Ddz *d, int dir);
bool ddzHumanConfirmBid(Ddz *d);

void ddzToggleCard(Ddz *d);
void ddzClearSelection(Ddz *d);
void ddzMoveCursor(Ddz *d, int delta);
void ddzJumpCursor(Ddz *d, int delta);
bool ddzPlaySelected(Ddz *d);
void ddzPass(Ddz *d);
void ddzHint(Ddz *d);

void ddzAiAct(Ddz *d);

bool ddzHumanTurn(const Ddz *d);
int ddzSideOf(const Ddz *d, int seat); /* 0 landlord, 1 farmers */
const char *ddzSeatName(int seat);

#endif
