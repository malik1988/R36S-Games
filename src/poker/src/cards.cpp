#include "cards.h"

#include <algorithm>
#include <cstdio>

namespace {

int ddzSortValue(Card c)
{
    return ddzValue(c) * 8 + (3 - cardSuit(c));
}

} // namespace

unsigned rngNext(unsigned *state)
{
    unsigned x = *state ? *state : 0x9E3779B9u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

void deck54(Card *out)
{
    for (int i = 0; i < 54; ++i) out[i].id = i;
}

void deck108(Card *out)
{
    for (int i = 0; i < 108; ++i) out[i].id = i % 54;
}

void shuffleCards(Card *cards, int n, unsigned *rng)
{
    for (int i = n - 1; i > 0; --i) {
        int j = (int)(rngNext(rng) % (unsigned)(i + 1));
        Card tmp = cards[i];
        cards[i] = cards[j];
        cards[j] = tmp;
    }
}

void sortDdzHand(Card *cards, int n)
{
    std::sort(cards, cards + n, [](Card a, Card b) {
        int va = ddzSortValue(a);
        int vb = ddzSortValue(b);
        if (va != vb) return va > vb;
        return a.id < b.id;
    });
}

const char *rankText(int rank)
{
    switch (rank) {
    case 2: return "2";
    case 3: return "3";
    case 4: return "4";
    case 5: return "5";
    case 6: return "6";
    case 7: return "7";
    case 8: return "8";
    case 9: return "9";
    case 10: return "10";
    case 11: return "J";
    case 12: return "Q";
    case 13: return "K";
    case 14: return "A";
    case 15: return "2";
    case 16: return "小";
    case 17: return "大";
    default: return "?";
    }
}

const char *rankLabel(int rank)
{
    if (rank == 16) return "小王";
    if (rank == 17) return "大王";
    return rankText(rank);
}

const char *suitName(int suit)
{
    switch (suit) {
    case SUIT_SPADE: return "黑桃";
    case SUIT_HEART: return "红桃";
    case SUIT_CLUB: return "梅花";
    case SUIT_DIAMOND: return "方块";
    default: return "王";
    }
}
