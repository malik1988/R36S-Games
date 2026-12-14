#include "combo.h"

#include <cstring>

namespace {

Combo makeCombo(int type, int key, int len)
{
    Combo c;
    c.type = type;
    c.key = key;
    c.len = len;
    return c;
}

Combo noneCombo()
{
    return makeCombo(CMB_NONE, 0, 0);
}

void countRanks(const Card *cards, int n, int cnt[18])
{
    std::memset(cnt, 0, sizeof(int) * 18);
    for (int i = 0; i < n; ++i) {
        int r = ddzValue(cards[i]);
        if (r >= 3 && r <= 17) ++cnt[r];
    }
}

} // namespace

Combo comboClassify(const Card *cards, int n)
{
    if (n <= 0 || n > 20) return noneCombo();

    int cnt[18];
    countRanks(cards, n, cnt);

    /* Rocket. */
    if (n == 2 && cnt[16] == 1 && cnt[17] == 1)
        return makeCombo(CMB_ROCKET, 99, 0);

    /* Bomb. */
    if (n == 4) {
        for (int r = 3; r <= 15; ++r)
            if (cnt[r] == 4) return makeCombo(CMB_BOMB, r, 0);
    }

    if (n == 1) {
        int r = ddzValue(cards[0]);
        return makeCombo(CMB_SINGLE, r, 0);
    }

    if (n == 2 && cnt[16] == 0 && cnt[17] == 0) {
        for (int r = 3; r <= 15; ++r)
            if (cnt[r] == 2) return makeCombo(CMB_PAIR, r, 0);
    }

    if (n == 3) {
        for (int r = 3; r <= 15; ++r)
            if (cnt[r] == 3) return makeCombo(CMB_TRIPLE, r, 0);
    }

    if (n == 4) {
        for (int r = 3; r <= 15; ++r)
            if (cnt[r] == 3) return makeCombo(CMB_TRIPLE_ONE, r, 0);
    }

    if (n == 5) {
        int triple = -1;
        int pair = -1;
        for (int r = 3; r <= 15; ++r) {
            if (cnt[r] == 3) triple = r;
            else if (cnt[r] == 2) pair = r;
        }
        if (triple >= 0 && pair >= 0)
            return makeCombo(CMB_TRIPLE_TWO, triple, 0);
    }

    /* Four with two. Checked before chains; shapes never overlap. */
    if (n == 6 || n == 8) {
        int quad = -1;
        for (int r = 3; r <= 15; ++r)
            if (cnt[r] == 4) quad = r;
        if (quad >= 0) {
            if (n == 6) return makeCombo(CMB_FOUR_TWO_SINGLE, quad, 0);
            int pairRanks = 0;
            bool ok = true;
            for (int r = 3; r <= 17; ++r) {
                if (r == quad || cnt[r] == 0) continue;
                if (cnt[r] != 2) { ok = false; break; }
                ++pairRanks;
            }
            if (ok && pairRanks == 2)
                return makeCombo(CMB_FOUR_TWO_PAIR, quad, 0);
            return noneCombo();
        }
    }

    /* Plain straight. */
    if (n >= 5) {
        bool allOne = true;
        int minR = 99, maxR = -1, distinct = 0;
        for (int r = 3; r <= 17; ++r) {
            if (!cnt[r]) continue;
            ++distinct;
            if (cnt[r] != 1) allOne = false;
            if (r < minR) minR = r;
            if (r > maxR) maxR = r;
        }
        if (allOne && minR >= 3 && maxR <= 14 &&
            maxR - minR + 1 == distinct && distinct == n)
            return makeCombo(CMB_STRAIGHT, minR, n);
    }

    /* Pair chain. */
    if (n >= 6 && n % 2 == 0) {
        bool allTwo = true;
        int minR = 99, maxR = -1, distinct = 0;
        for (int r = 3; r <= 17; ++r) {
            if (!cnt[r]) continue;
            ++distinct;
            if (cnt[r] != 2) allTwo = false;
            if (r < minR) minR = r;
            if (r > maxR) maxR = r;
        }
        if (allTwo && distinct >= 3 && minR >= 3 && maxR <= 14 &&
            maxR - minR + 1 == distinct && distinct * 2 == n)
            return makeCombo(CMB_PAIR_STRAIGHT, minR, distinct);
    }

    /* Pure plane. */
    if (n >= 6 && n % 3 == 0) {
        bool allThree = true;
        int minR = 99, maxR = -1, distinct = 0;
        for (int r = 3; r <= 17; ++r) {
            if (!cnt[r]) continue;
            ++distinct;
            if (cnt[r] != 3) allThree = false;
            if (r < minR) minR = r;
            if (r > maxR) maxR = r;
        }
        if (allThree && distinct >= 2 && minR >= 3 && maxR <= 14 &&
            maxR - minR + 1 == distinct && distinct * 3 == n)
            return makeCombo(CMB_PLANE, minR, distinct);
    }

    /* Plane with wings: k consecutive triples plus k singles or k pairs. */
    if (n >= 8 && (n % 4 == 0 || n % 5 == 0)) {
        for (int pairWings = 0; pairWings <= 1; ++pairWings) {
            int unit = pairWings ? 5 : 4;
            if (n % unit != 0) continue;
            int k = n / unit;
            if (k < 2) continue;
            for (int start = 3; start + k - 1 <= 14; ++start) {
                bool ok = true;
                for (int i = 0; i < k; ++i)
                    if (cnt[start + i] < 3) ok = false;
                if (!ok) continue;

                int rest[18];
                std::memcpy(rest, cnt, sizeof(rest));
                for (int i = 0; i < k; ++i) rest[start + i] -= 3;

                bool overlap = false;
                for (int i = 0; i < k; ++i)
                    if (rest[start + i] != 0) overlap = true;
                if (overlap) continue;

                int restCards = 0;
                int restMax = 0;
                int restRanks = 0;
                for (int r = 3; r <= 17; ++r) {
                    if (!rest[r]) continue;
                    restCards += rest[r];
                    ++restRanks;
                    if (rest[r] > restMax) restMax = rest[r];
                }
                if (pairWings) {
                    if (restCards == k * 2 && restRanks == k && restMax == 2)
                        return makeCombo(CMB_PLANE_PAIR, start, k);
                } else {
                    /* Wings may include a pair, but not a triple or bomb. */
                    if (restCards == k && restMax <= 2)
                        return makeCombo(CMB_PLANE_SINGLE, start, k);
                }
            }
        }
    }

    return noneCombo();
}

bool comboBeats(const Combo &cand, const Combo &last)
{
    if (cand.type == CMB_NONE) return false;
    if (last.type == CMB_NONE) return true;
    if (cand.type == CMB_ROCKET) return last.type != CMB_ROCKET;
    if (last.type == CMB_ROCKET) return false;
    if (cand.type == CMB_BOMB && last.type != CMB_BOMB) return true;
    if (last.type == CMB_BOMB && cand.type != CMB_BOMB) return false;
    if (cand.type != last.type) return false;
    if (comboIsChain(cand.type) && cand.len != last.len) return false;
    return cand.key > last.key;
}

bool comboIsBomb(int type)
{
    return type == CMB_BOMB || type == CMB_ROCKET;
}

bool comboIsChain(int type)
{
    return type == CMB_STRAIGHT || type == CMB_PAIR_STRAIGHT ||
           type == CMB_PLANE || type == CMB_PLANE_SINGLE ||
           type == CMB_PLANE_PAIR;
}

const char *comboName(int type)
{
    switch (type) {
    case CMB_SINGLE: return "单张";
    case CMB_PAIR: return "对子";
    case CMB_TRIPLE: return "三张";
    case CMB_TRIPLE_ONE: return "三带一";
    case CMB_TRIPLE_TWO: return "三带二";
    case CMB_STRAIGHT: return "顺子";
    case CMB_PAIR_STRAIGHT: return "连对";
    case CMB_PLANE: return "飞机";
    case CMB_PLANE_SINGLE: return "飞机带单";
    case CMB_PLANE_PAIR: return "飞机带对";
    case CMB_FOUR_TWO_SINGLE: return "四带二";
    case CMB_FOUR_TWO_PAIR: return "四带两对";
    case CMB_BOMB: return "炸弹";
    case CMB_ROCKET: return "王炸";
    default: return "";
    }
}
