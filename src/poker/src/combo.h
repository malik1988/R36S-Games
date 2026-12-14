#ifndef POKER_COMBO_H
#define POKER_COMBO_H

#include "cards.h"

enum ComboType {
    CMB_NONE = 0,
    CMB_SINGLE,
    CMB_PAIR,
    CMB_TRIPLE,
    CMB_TRIPLE_ONE,
    CMB_TRIPLE_TWO,
    CMB_STRAIGHT,
    CMB_PAIR_STRAIGHT,
    CMB_PLANE,
    CMB_PLANE_SINGLE,
    CMB_PLANE_PAIR,
    CMB_FOUR_TWO_SINGLE,
    CMB_FOUR_TWO_PAIR,
    CMB_BOMB,
    CMB_ROCKET
};

struct Combo {
    int type;
    int key;   /* rank that decides comparisons */
    int len;   /* chain length in pairs/triples, 0 for fixed shapes */
};

Combo comboClassify(const Card *cards, int n);
bool comboBeats(const Combo &cand, const Combo &last);
bool comboIsBomb(int type);
bool comboIsChain(int type);
const char *comboName(int type);

#endif
