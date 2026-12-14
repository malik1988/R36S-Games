#ifndef POKER_CARDS_H
#define POKER_CARDS_H

/* A card is identified by a 0..53 base id.
   0..51: suit * 13 + (rank - 2), suits are spade, heart, club, diamond.
   52: small joker, 53: big joker.
   Sheng Ji uses two full decks, so the same base id can appear twice. */
struct Card {
    int id;
};

enum {
    SUIT_SPADE = 0,
    SUIT_HEART = 1,
    SUIT_CLUB = 2,
    SUIT_DIAMOND = 3,
    SUIT_JOKER = 4,
    TRUMP_CAT = 4
};

inline bool cardValid(Card c)
{
    return c.id >= 0 && c.id < 54;
}

inline bool cardIsJoker(Card c)
{
    return c.id >= 52;
}

inline int cardSuit(Card c)
{
    return c.id < 52 ? c.id / 13 : SUIT_JOKER;
}

/* 2..14 for normal cards, 16 small joker, 17 big joker. */
inline int cardRank(Card c)
{
    if (c.id < 52) return c.id % 13 + 2;
    return c.id == 52 ? 16 : 17;
}

/* Dou Dizhu order: 3..14, 2 -> 15, jokers 16/17. */
inline int ddzValue(Card c)
{
    int r = cardRank(c);
    return r == 2 ? 15 : r;
}

inline bool cardSame(Card a, Card b)
{
    return a.id == b.id;
}

unsigned rngNext(unsigned *state);
void deck54(Card *out);
void deck108(Card *out);
void shuffleCards(Card *cards, int n, unsigned *rng);
void sortDdzHand(Card *cards, int n);

const char *rankText(int rank);
const char *rankLabel(int rank);
const char *suitName(int suit);

#endif
