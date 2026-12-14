#include "ddz.h"

#include "audio.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

struct Cand {
    Card cards[DDZ_MAX_HAND];
    int n;
    Combo combo;
};

/* Spoken announcements for singles ("一个A") and pairs ("对K"). */
int singleVoiceId(int key)
{
    if (key == 16) return V_SINGLE_JOKER_S;
    if (key == 17) return V_SINGLE_JOKER_B;
    if (key == 15) return V_SINGLE_2;
    if (key < 3 || key > 14) return -1;
    return V_SINGLE_3 + (key - 3);
}

int pairVoiceId(int key)
{
    if (key == 15) return V_PAIR_2;
    if (key < 3 || key > 14) return -1;
    return V_PAIR_3 + (key - 3);
}

const char *DDZ_NAMES[3] = {"你", "西家", "东家"};

void setMessage(Ddz *d, const char *text)
{
    std::snprintf(d->message, sizeof(d->message), "%s", text);
    d->messageTimer = 2200;
}

void clearSeatPlays(Ddz *d)
{
    for (int i = 0; i < 3; ++i) d->seatPlay[i].n = 0;
}

void countHand(const Card *hand, int n, int cnt[18])
{
    std::memset(cnt, 0, sizeof(int) * 18);
    for (int i = 0; i < n; ++i) {
        int v = ddzValue(hand[i]);
        if (v >= 3 && v <= 17) ++cnt[v];
    }
}

int buildCards(const Card *hand, int n, const int need[18], Card *out)
{
    bool used[DDZ_MAX_HAND];
    std::memset(used, 0, sizeof(used));
    int m = 0;
    for (int r = 3; r <= 17; ++r) {
        for (int k = 0; k < need[r]; ++k) {
            int found = -1;
            for (int i = 0; i < n; ++i) {
                if (!used[i] && ddzValue(hand[i]) == r) {
                    found = i;
                    break;
                }
            }
            if (found < 0) return -1;
            used[found] = true;
            out[m++] = hand[found];
        }
    }
    return m;
}

bool removeCards(Card *hand, int *n, const Card *cards, int m)
{
    bool used[DDZ_MAX_HAND];
    std::memset(used, 0, sizeof(used));
    for (int k = 0; k < m; ++k) {
        int found = -1;
        for (int i = 0; i < *n; ++i) {
            if (!used[i] && hand[i].id == cards[k].id) {
                found = i;
                break;
            }
        }
        if (found < 0) return false;
        used[found] = true;
    }
    int write = 0;
    for (int i = 0; i < *n; ++i)
        if (!used[i]) hand[write++] = hand[i];
    *n = write;
    return true;
}

void tryAdd(const Card *hand, int n, int need[18], Cand *out, int *total, int max)
{
    if (*total >= max) return;
    Card cards[DDZ_MAX_HAND];
    int m = buildCards(hand, n, need, cards);
    if (m <= 0) return;
    Combo c = comboClassify(cards, m);
    if (c.type == CMB_NONE) return;
    Cand &cand = out[*total];
    cand.n = m;
    cand.combo = c;
    std::memcpy(cand.cards, cards, sizeof(Card) * m);
    ++*total;
}

/* All sensible plays that can be formed from the hand. */
int collectCandidates(const Card *hand, int n, Cand *out, int max)
{
    int cnt[18];
    countHand(hand, n, cnt);
    int need[18];
    int total = 0;

    std::memset(need, 0, sizeof(need));
    if (cnt[16] > 0 && cnt[17] > 0) {
        need[16] = need[17] = 1;
        tryAdd(hand, n, need, out, &total, max);
    }

    for (int r = 3; r <= 17; ++r) {
        if (cnt[r] <= 0) continue;
        std::memset(need, 0, sizeof(need));
        need[r] = 1;
        tryAdd(hand, n, need, out, &total, max);

        if (r <= 15 && cnt[r] >= 2) {
            std::memset(need, 0, sizeof(need));
            need[r] = 2;
            tryAdd(hand, n, need, out, &total, max);
        }
        if (r <= 15 && cnt[r] >= 3) {
            std::memset(need, 0, sizeof(need));
            need[r] = 3;
            tryAdd(hand, n, need, out, &total, max);
        }
        if (r <= 15 && cnt[r] >= 4) {
            std::memset(need, 0, sizeof(need));
            need[r] = 4;
            tryAdd(hand, n, need, out, &total, max);
        }
    }

    /* Triple with a single or a pair. Attachments only change the shape,
       so the three lowest options are enough for the AI. */
    for (int t = 3; t <= 15; ++t) {
        if (cnt[t] < 3) continue;
        int picks = 0;
        for (int s = 3; s <= 17 && picks < 3; ++s) {
            if (s == t || cnt[s] <= 0) continue;
            std::memset(need, 0, sizeof(need));
            need[t] = 3;
            need[s] = 1;
            tryAdd(hand, n, need, out, &total, max);
            ++picks;
        }
        picks = 0;
        for (int s = 3; s <= 15 && picks < 2; ++s) {
            if (s == t || cnt[s] < 2) continue;
            std::memset(need, 0, sizeof(need));
            need[t] = 3;
            need[s] = 2;
            tryAdd(hand, n, need, out, &total, max);
            ++picks;
        }
    }

    for (int start = 3; start <= 10; ++start) {
        for (int len = 5; start + len - 1 <= 14; ++len) {
            bool ok = true;
            std::memset(need, 0, sizeof(need));
            for (int i = 0; i < len; ++i) {
                if (cnt[start + i] < 1) ok = false;
                need[start + i] = 1;
            }
            if (ok) tryAdd(hand, n, need, out, &total, max);
        }
    }

    for (int start = 3; start <= 12; ++start) {
        for (int len = 3; start + len - 1 <= 14; ++len) {
            bool ok = true;
            std::memset(need, 0, sizeof(need));
            for (int i = 0; i < len; ++i) {
                if (cnt[start + i] < 2) ok = false;
                need[start + i] = 2;
            }
            if (ok) tryAdd(hand, n, need, out, &total, max);
        }
    }

    for (int k = 2; k <= 6; ++k) {
        for (int start = 3; start + k - 1 <= 14; ++start) {
            bool ok = true;
            for (int i = 0; i < k; ++i)
                if (cnt[start + i] < 3) ok = false;
            if (!ok) continue;

            std::memset(need, 0, sizeof(need));
            for (int i = 0; i < k; ++i) need[start + i] = 3;
            tryAdd(hand, n, need, out, &total, max);

            /* Single wings. */
            int got = 0;
            int wing[18];
            std::memset(wing, 0, sizeof(wing));
            for (int r = 3; r <= 17 && got < k; ++r) {
                if (r >= start && r < start + k) continue;
                int take = cnt[r] < 2 ? cnt[r] : 2;
                if (take > k - got) take = k - got;
                if (take > 0) {
                    wing[r] = take;
                    got += take;
                }
            }
            if (got == k) {
                for (int r = 3; r <= 17; ++r) need[r] += wing[r];
                tryAdd(hand, n, need, out, &total, max);
            }

            /* Pair wings. */
            int pairs = 0;
            std::memset(wing, 0, sizeof(wing));
            for (int r = 3; r <= 15 && pairs < k; ++r) {
                if (r >= start && r < start + k) continue;
                if (cnt[r] >= 2) {
                    wing[r] = 2;
                    ++pairs;
                }
            }
            if (pairs == k) {
                std::memset(need, 0, sizeof(need));
                for (int i = 0; i < k; ++i) need[start + i] = 3;
                for (int r = 3; r <= 15; ++r) need[r] += wing[r];
                tryAdd(hand, n, need, out, &total, max);
            }
        }
    }

    for (int q = 3; q <= 15; ++q) {
        if (cnt[q] != 4) continue;
        int got = 0;
        std::memset(need, 0, sizeof(need));
        need[q] = 4;
        for (int r = 3; r <= 17 && got < 2; ++r) {
            if (r == q) continue;
            int take = cnt[r] < 2 ? cnt[r] : 2;
            if (take > 2 - got) take = 2 - got;
            if (take > 0) {
                need[r] = take;
                got += take;
            }
        }
        if (got == 2) tryAdd(hand, n, need, out, &total, max);

        int pairs = 0;
        std::memset(need, 0, sizeof(need));
        need[q] = 4;
        for (int r = 3; r <= 15 && pairs < 2; ++r) {
            if (r == q || cnt[r] < 2) continue;
            need[r] = 2;
            ++pairs;
        }
        if (pairs == 2) tryAdd(hand, n, need, out, &total, max);
    }

    return total;
}

bool findRun(const int *cnt, int need, int minLen, int *start, int *len)
{
    int bestStart = -1;
    int bestLen = 0;
    for (int s = 3; s <= 14; ++s) {
        int l = 0;
        while (s + l <= 14 && cnt[s + l] >= need) ++l;
        if (l > bestLen) {
            bestLen = l;
            bestStart = s;
        }
    }
    if (bestLen >= minLen) {
        *start = bestStart;
        *len = bestLen;
        return true;
    }
    return false;
}

bool addRunGroup(const Card *hand, int n, int *cnt, int start, int len, int per,
                 Cand *out, int *total, int max)
{
    int need[18];
    std::memset(need, 0, sizeof(need));
    for (int i = 0; i < len; ++i) need[start + i] = per;
    Card cards[DDZ_MAX_HAND];
    int m = buildCards(hand, n, need, cards);
    if (m <= 0) return false;
    Combo c = comboClassify(cards, m);
    if (c.type == CMB_NONE) return false;
    Cand &cand = out[*total];
    cand.n = m;
    cand.combo = c;
    std::memcpy(cand.cards, cards, sizeof(Card) * m);
    for (int i = 0; i < len; ++i) cnt[start + i] -= per;
    ++*total;
    return true;
}

/* Greedy decomposition into groups, used when the AI leads. */
int extractGroups(const Card *hand, int n, Cand *out, int max)
{
    int cnt[18];
    countHand(hand, n, cnt);
    int total = 0;
    int need[18];

    if (cnt[16] > 0 && cnt[17] > 0) {
        std::memset(need, 0, sizeof(need));
        need[16] = need[17] = 1;
        Card cards[DDZ_MAX_HAND];
        int m = buildCards(hand, n, need, cards);
        if (m > 0) {
            Combo c = comboClassify(cards, m);
            if (c.type != CMB_NONE) {
                out[total].n = m;
                out[total].combo = c;
                std::memcpy(out[total].cards, cards, sizeof(Card) * m);
                ++total;
                --cnt[16];
                --cnt[17];
            }
        }
    }

    for (int r = 3; r <= 15; ++r) {
        if (cnt[r] != 4) continue;
        if (!addRunGroup(hand, n, cnt, r, 1, 4, out, &total, max)) break;
    }

    for (;;) {
        int start = 0, len = 0;
        if (!findRun(cnt, 3, 2, &start, &len)) break;
        if (!addRunGroup(hand, n, cnt, start, len, 3, out, &total, max)) break;
    }

    for (;;) {
        int start = 0, len = 0;
        if (!findRun(cnt, 1, 5, &start, &len)) break;
        if (!addRunGroup(hand, n, cnt, start, len, 1, out, &total, max)) break;
    }

    for (;;) {
        int start = 0, len = 0;
        if (!findRun(cnt, 2, 3, &start, &len)) break;
        if (!addRunGroup(hand, n, cnt, start, len, 2, out, &total, max)) break;
    }

    for (int r = 3; r <= 15; ++r) {
        if (cnt[r] < 3) continue;
        bool added = false;
        int p = -1;
        for (int s = 3; s <= 15; ++s) {
            if (s != r && cnt[s] >= 2) { p = s; break; }
        }
        if (p >= 0) {
            std::memset(need, 0, sizeof(need));
            need[r] = 3;
            need[p] = 2;
            Card cards[DDZ_MAX_HAND];
            int m = buildCards(hand, n, need, cards);
            if (m > 0) {
                Combo c = comboClassify(cards, m);
                if (c.type == CMB_TRIPLE_TWO) {
                    out[total].n = m;
                    out[total].combo = c;
                    std::memcpy(out[total].cards, cards, sizeof(Card) * m);
                    ++total;
                    cnt[r] -= 3;
                    cnt[p] -= 2;
                    added = true;
                }
            }
        }
        if (added) continue;
        int s = -1;
        for (int t = 3; t <= 17; ++t) {
            if (t != r && cnt[t] > 0) { s = t; break; }
        }
        if (s >= 0) {
            std::memset(need, 0, sizeof(need));
            need[r] = 3;
            need[s] = 1;
            Card cards[DDZ_MAX_HAND];
            int m = buildCards(hand, n, need, cards);
            if (m > 0) {
                Combo c = comboClassify(cards, m);
                if (c.type == CMB_TRIPLE_ONE) {
                    out[total].n = m;
                    out[total].combo = c;
                    std::memcpy(out[total].cards, cards, sizeof(Card) * m);
                    ++total;
                    cnt[r] -= 3;
                    cnt[s] -= 1;
                    added = true;
                }
            }
        }
        if (added) continue;
        if (addRunGroup(hand, n, cnt, r, 1, 3, out, &total, max)) continue;
        cnt[r] = 0;
    }

    for (int r = 3; r <= 15; ++r) {
        if (cnt[r] == 2) {
            if (addRunGroup(hand, n, cnt, r, 1, 2, out, &total, max)) continue;
        }
    }

    for (int r = 3; r <= 17; ++r) {
        while (cnt[r] > 0) {
            if (!addRunGroup(hand, n, cnt, r, 1, 1, out, &total, max)) {
                cnt[r] = 0;
                break;
            }
        }
    }

    return total;
}

int breakPenalty(const Card *hand, int n, const Cand &cand)
{
    int cnt[18];
    countHand(hand, n, cnt);
    int used[18];
    std::memset(used, 0, sizeof(used));
    for (int i = 0; i < cand.n; ++i) {
        int v = ddzValue(cand.cards[i]);
        if (v >= 3 && v <= 17) ++used[v];
    }
    int pen = 0;
    for (int r = 3; r <= 15; ++r) {
        if (!used[r]) continue;
        bool wholeBomb = cand.combo.type == CMB_BOMB && cand.combo.key == r;
        bool rocket = cand.combo.type == CMB_ROCKET;
        if (cnt[r] == 4 && !wholeBomb && !rocket) pen += 600;
        else if (cnt[r] == 3 && used[r] < 3) pen += 50;
        else if (cnt[r] == 2 && used[r] < 2) pen += 20;
    }
    return pen;
}

bool aiChooseLead(Ddz *d, int seat, DdzPlay *out)
{
    Cand groups[32];
    int gn = extractGroups(d->hands[seat], d->counts[seat], groups, 32);
    if (gn <= 0) return false;

    int handN = d->counts[seat];
    for (int i = 0; i < gn; ++i) {
        if (groups[i].n == handN) {
            out->n = groups[i].n;
            out->combo = groups[i].combo;
            std::memcpy(out->cards, groups[i].cards, sizeof(Card) * out->n);
            return true;
        }
    }

    bool hasNonBomb = false;
    for (int i = 0; i < gn; ++i)
        if (!comboIsBomb(groups[i].combo.type)) hasNonBomb = true;

    /* Feed a one-card farmer partner with the lowest single. */
    if (seat != d->landlord) {
        int partner = 3 - d->landlord - seat;
        if (d->counts[partner] == 1 && d->counts[d->landlord] > 1) {
            int best = -1;
            for (int i = 0; i < gn; ++i) {
                if (comboIsBomb(groups[i].combo.type)) continue;
                if (groups[i].n != 1) continue;
                if (best < 0 || groups[i].combo.key < groups[best].combo.key) best = i;
            }
            if (best < 0) {
                for (int i = 0; i < gn; ++i) {
                    if (comboIsBomb(groups[i].combo.type)) continue;
                    if (best < 0 || groups[i].combo.key < groups[best].combo.key) best = i;
                }
            }
            if (best >= 0) {
                out->n = groups[best].n;
                out->combo = groups[best].combo;
                std::memcpy(out->cards, groups[best].cards, sizeof(Card) * out->n);
                return true;
            }
        }
    }

    bool oppOne = false;
    for (int s = 0; s < 3; ++s) {
        if (s == seat) continue;
        if (ddzSideOf(d, s) != ddzSideOf(d, seat) && d->counts[s] == 1)
            oppOne = true;
    }

    bool hasMulti = false;
    for (int i = 0; i < gn; ++i) {
        if (comboIsBomb(groups[i].combo.type)) continue;
        if (groups[i].n >= 2) hasMulti = true;
    }

    int best = -1;
    int bestScore = 1000000;
    for (int i = 0; i < gn; ++i) {
        int type = groups[i].combo.type;
        bool bomb = comboIsBomb(type);
        if (bomb && hasNonBomb) continue;
        if (oppOne && hasMulti && groups[i].n == 1) continue;

        int score;
        if (oppOne && !hasMulti) {
            score = -groups[i].combo.key * 10;
        } else {
            score = groups[i].combo.key * 10 - groups[i].n * 4;
            if (type == CMB_SINGLE && groups[i].combo.key >= 15) score += 90;
            if (bomb) score += 400;
        }
        if (score < bestScore) {
            bestScore = score;
            best = i;
        }
    }

    if (best < 0) return false;
    out->n = groups[best].n;
    out->combo = groups[best].combo;
    std::memcpy(out->cards, groups[best].cards, sizeof(Card) * out->n);
    return true;
}

bool aiChoosePlay(Ddz *d, int seat, DdzPlay *out)
{
    if (d->last.n == 0) return aiChooseLead(d, seat, out);

    int handN = d->counts[seat];
    if (seat != d->landlord) {
        int partner = 3 - d->landlord - seat;
        if (d->lastOwner == partner) {
            Cand cands[400];
            int cn = collectCandidates(d->hands[seat], handN, cands, 400);
            for (int i = 0; i < cn; ++i) {
                if (cands[i].n != handN) continue;
                if (!comboBeats(cands[i].combo, d->last.combo)) continue;
                out->n = cands[i].n;
                out->combo = cands[i].combo;
                std::memcpy(out->cards, cands[i].cards, sizeof(Card) * out->n);
                return true;
            }
            return false;
        }
    }

    Cand cands[400];
    int cn = collectCandidates(d->hands[seat], handN, cands, 400);

    int bestNon = -1;
    int bestNonScore = 1000000;
    int bestBomb = -1;
    int bestBombKey = 999;

    for (int i = 0; i < cn; ++i) {
        if (!comboBeats(cands[i].combo, d->last.combo)) continue;
        if (comboIsBomb(cands[i].combo.type)) {
            if (cands[i].combo.key < bestBombKey) {
                bestBombKey = cands[i].combo.key;
                bestBomb = i;
            }
            continue;
        }
        int score = cands[i].combo.key * 10 +
                    breakPenalty(d->hands[seat], handN, cands[i]);
        if (score < bestNonScore) {
            bestNonScore = score;
            bestNon = i;
        }
    }

    if (bestNon >= 0) {
        out->n = cands[bestNon].n;
        out->combo = cands[bestNon].combo;
        std::memcpy(out->cards, cands[bestNon].cards, sizeof(Card) * out->n);
        return true;
    }

    if (bestBomb < 0) return false;

    int oppMin = 99;
    for (int s = 0; s < 3; ++s) {
        if (s != seat && ddzSideOf(d, s) != ddzSideOf(d, seat) &&
            d->counts[s] < oppMin)
            oppMin = d->counts[s];
    }
    bool use = false;
    if (oppMin <= 2) use = true;
    if (d->last.n >= 4) use = true;
    if (handN <= 6) use = true;
    if (d->last.combo.type == CMB_BOMB || d->last.combo.type == CMB_ROCKET) use = true;
    if (!use) return false;

    out->n = cands[bestBomb].n;
    out->combo = cands[bestBomb].combo;
    std::memcpy(out->cards, cands[bestBomb].cards, sizeof(Card) * out->n);
    return true;
}

void settle(Ddz *d, int winnerSeat)
{
    d->winner = winnerSeat;
    bool landlordWon = winnerSeat == d->landlord;
    d->humanWin = (d->landlord == 0) ? (landlordWon ? 1 : 0)
                                     : (landlordWon ? 0 : 1);

    d->spring = 0;
    if (landlordWon && !d->farmerPlayed) {
        d->spring = 1;
        d->multiplier *= 2;
    } else if (!landlordWon && d->landlordPlays <= 1) {
        d->spring = 2;
        d->multiplier *= 2;
    }

    d->points = d->bidValue * d->multiplier * 10;
    if (d->humanWin) d->score += d->points;
    else d->score -= d->points;

    d->phase = DDZ_OVER;
    d->sfx = d->humanWin ? 2 : 3;
    if (d->winner == d->landlord)
        setMessage(d, "地主出完了牌，地主获胜");
    else
        setMessage(d, "农民出完了牌，农民获胜");
}

bool applyPlay(Ddz *d, int seat, const Card *cards, int n)
{
    if (d->phase != DDZ_PLAY || seat != d->turn) return false;
    Combo combo = comboClassify(cards, n);
    if (combo.type == CMB_NONE) return false;
    if (d->last.n > 0 && !comboBeats(combo, d->last.combo)) return false;
    if (!removeCards(d->hands[seat], &d->counts[seat], cards, n)) return false;

    bool newTrick = d->last.n == 0;
    if (newTrick) {
        std::memset(d->action, 0, sizeof(d->action));
        for (int i = 0; i < 3; ++i) d->seatPlay[i].n = 0;
    }
    d->last.combo = combo;
    d->last.n = n;
    std::memcpy(d->last.cards, cards, sizeof(Card) * n);
    d->seatPlay[seat].combo = combo;
    d->seatPlay[seat].n = n;
    std::memcpy(d->seatPlay[seat].cards, cards, sizeof(Card) * n);
    d->lastOwner = seat;
    d->passCount = 0;
    d->action[seat] = 1;

    if (comboIsBomb(combo.type)) {
        d->multiplier *= 2;
        ++d->bombs;
        d->sfx = 7;
    } else {
        d->sfx = 1;
    }

    if (seat == d->landlord) ++d->landlordPlays;
    else d->farmerPlayed = 1;
    d->cardsPlayed += n;

    int voiceId = -1;
    switch (combo.type) {
    case CMB_SINGLE: voiceId = singleVoiceId(combo.key); break;
    case CMB_PAIR: voiceId = pairVoiceId(combo.key); break;
    case CMB_STRAIGHT: voiceId = V_STRAIGHT; break;
    case CMB_PAIR_STRAIGHT: voiceId = V_PAIR_STRAIGHT; break;
    case CMB_PLANE:
    case CMB_PLANE_SINGLE:
    case CMB_PLANE_PAIR: voiceId = V_PLANE; break;
    case CMB_BOMB: voiceId = V_BOMB; break;
    case CMB_ROCKET: voiceId = V_ROCKET; break;
    default: break;
    }
    if (voiceId >= 0) audioPlayVoice(voiceId);

    if (seat == 0) ddzClearSelection(d);
    if (d->cursor >= d->counts[0] && d->counts[0] > 0) d->cursor = d->counts[0] - 1;
    if (d->counts[0] == 0) d->cursor = 0;

    if (d->counts[seat] == 0) {
        settle(d, seat);
        return true;
    }

    d->turn = (seat + 1) % 3;
    d->aiTimer = 700 + (int)(rngNext(&d->rng) % 350);
    return true;
}

} // namespace

const char *ddzSeatName(int seat)
{
    return (seat >= 0 && seat < 3) ? DDZ_NAMES[seat] : "?";
}

int ddzSideOf(const Ddz *d, int seat)
{
    return seat == d->landlord ? 0 : 1;
}

bool ddzHumanTurn(const Ddz *d)
{
    if (d->phase == DDZ_BID) return d->bidTurn == 0;
    if (d->phase == DDZ_PLAY) return d->turn == 0;
    return false;
}

void ddzNewMatch(Ddz *d, unsigned seed)
{
    std::memset(d, 0, sizeof(*d));
    d->rng = seed ? seed : 0x1234ABCDu;
    d->score = 0;
    d->roundNo = 0;
    d->landlord = -1;
    d->phase = DDZ_BID;
    ddzNewRound(d);
}

void ddzNewRound(Ddz *d)
{
    Card deck[54];
    deck54(deck);
    shuffleCards(deck, 54, &d->rng);

    for (int s = 0; s < 3; ++s) {
        d->counts[s] = 17;
        for (int i = 0; i < 17; ++i) d->hands[s][i] = deck[s * 17 + i];
        sortDdzHand(d->hands[s], d->counts[s]);
    }
    for (int i = 0; i < 3; ++i) d->bottom[i] = deck[51 + i];

    d->phase = DDZ_BID;
    d->landlord = -1;
    d->bidsMade = 0;
    d->highestBid = 0;
    d->highestBidder = -1;
    d->bidTurn = (int)(rngNext(&d->rng) % 3);
    d->bidCursor = 0;
    d->turn = 0;
    d->last.n = 0;
    d->last.combo.type = CMB_NONE;
    d->lastOwner = -1;
    d->passCount = 0;
    std::memset(d->action, 0, sizeof(d->action));
    clearSeatPlays(d);
    d->bidValue = 0;
    d->multiplier = 1;
    d->bombs = 0;
    d->spring = 0;
    d->winner = -1;
    d->humanWin = 0;
    d->points = 0;
    d->cursor = 0;
    d->selectedCount = 0;
    std::memset(d->selected, 0, sizeof(d->selected));
    d->farmerPlayed = 0;
    d->landlordPlays = 0;
    d->cardsPlayed = 0;
    d->aiTimer = 700;
    d->redealTimer = 0;
    d->message[0] = '\0';
    d->messageTimer = 0;
    d->sfx = 8;
    ++d->roundNo;
}

bool ddzBid(Ddz *d, int seat, int bid)
{
    if (d->phase != DDZ_BID || seat != d->bidTurn) return false;
    if (bid < 0 || bid > 3) return false;
    if (bid != 0 && bid <= d->highestBid) return false;

    char text[96];
    if (bid == 0)
        audioPlayVoice(V_NOBID);
    else if (bid != 3)
        audioPlayVoice(bid == 1 ? V_BID1 : V_BID2);
    if (bid == 0)
        std::snprintf(text, sizeof(text), "%s 不叫", ddzSeatName(seat));
    else
        std::snprintf(text, sizeof(text), "%s 叫 %d 分", ddzSeatName(seat), bid);
    setMessage(d, text);
    d->sfx = 5;

    ++d->bidsMade;
    if (bid > d->highestBid) {
        d->highestBid = bid;
        d->highestBidder = seat;
    }

    if (bid == 3 || d->bidsMade >= 3) {
        if (d->highestBid == 0) {
            d->phase = DDZ_REDEAL;
            d->redealTimer = 1500;
            setMessage(d, "三家都不叫，重新发牌");
            return true;
        }
        d->landlord = d->highestBidder;
        d->bidValue = d->highestBid;
        for (int i = 0; i < 3; ++i) {
            d->hands[d->landlord][d->counts[d->landlord]++] = d->bottom[i];
        }
        sortDdzHand(d->hands[d->landlord], d->counts[d->landlord]);
        d->phase = DDZ_PLAY;
        d->turn = d->landlord;
        d->aiTimer = 800;
        std::snprintf(text, sizeof(text), "%s 成为地主（%d 分）",
                      ddzSeatName(d->landlord), d->highestBid);
        setMessage(d, text);
        d->sfx = 9;
        audioPlayVoice(V_LORD);
        return true;
    }

    d->bidTurn = (d->bidTurn + 1) % 3;
    d->aiTimer = 700;
    return true;
}

int ddzAiBidValue(const Ddz *d, int seat)
{
    int cnt[18];
    countHand(d->hands[seat], d->counts[seat], cnt);
    int score = 0;
    score += cnt[16] * 5 + cnt[17] * 7;
    score += cnt[15] * 3;
    score += cnt[14] * 1;
    for (int r = 3; r <= 15; ++r) {
        if (cnt[r] == 4) score += 8;
        else if (cnt[r] == 3) score += 1;
    }
    if (cnt[16] > 0 && cnt[17] > 0) score += 6;

    int bid = score >= 22 ? 3 : score >= 15 ? 2 : score >= 9 ? 1 : 0;
    if (bid <= d->highestBid) bid = 0;
    return bid;
}

void ddzBidCursorMove(Ddz *d, int dir)
{
    if (d->phase != DDZ_BID) return;
    for (int step = 0; step < 4; ++step) {
        d->bidCursor = (d->bidCursor + (dir >= 0 ? 1 : 3)) % 4;
        if (d->bidCursor == 0 || d->bidCursor > d->highestBid) return;
    }
}

bool ddzHumanConfirmBid(Ddz *d)
{
    if (d->phase != DDZ_BID || d->bidTurn != 0) return false;
    int bid = d->bidCursor;
    if (bid != 0 && bid <= d->highestBid) {
        d->sfx = 4;
        return false;
    }
    return ddzBid(d, 0, bid);
}

void ddzToggleCard(Ddz *d)
{
    if (d->phase != DDZ_PLAY || d->turn != 0) return;
    if (d->cursor < 0 || d->cursor >= d->counts[0]) return;
    d->selected[d->cursor] = d->selected[d->cursor] ? 0 : 1;
    d->selectedCount += d->selected[d->cursor] ? 1 : -1;
    d->sfx = 5;
}

void ddzClearSelection(Ddz *d)
{
    std::memset(d->selected, 0, sizeof(d->selected));
    d->selectedCount = 0;
}

void ddzMoveCursor(Ddz *d, int delta)
{
    if (d->counts[0] <= 0) {
        d->cursor = 0;
        return;
    }
    d->cursor += delta;
    if (d->cursor < 0) d->cursor = 0;
    if (d->cursor >= d->counts[0]) d->cursor = d->counts[0] - 1;
}

void ddzJumpCursor(Ddz *d, int delta)
{
    ddzMoveCursor(d, delta);
}

bool ddzPlaySelected(Ddz *d)
{
    if (d->phase != DDZ_PLAY || d->turn != 0) return false;
    if (d->selectedCount <= 0) {
        setMessage(d, "先选好要出的牌");
        d->sfx = 4;
        return false;
    }

    Card cards[DDZ_MAX_HAND];
    int n = 0;
    for (int i = 0; i < d->counts[0]; ++i)
        if (d->selected[i]) cards[n++] = d->hands[0][i];

    Combo combo = comboClassify(cards, n);
    if (combo.type == CMB_NONE) {
        setMessage(d, "这些牌不是合法牌型");
        d->sfx = 4;
        return false;
    }
    if (d->last.n > 0 && !comboBeats(combo, d->last.combo)) {
        setMessage(d, "管不上上家的牌");
        d->sfx = 4;
        return false;
    }
    return applyPlay(d, 0, cards, n);
}

void ddzPass(Ddz *d)
{
    if (d->phase != DDZ_PLAY || d->turn != 0) return;
    if (d->last.n == 0) {
        setMessage(d, "你是先手，必须出牌");
        d->sfx = 4;
        return;
    }

    d->action[0] = 2;
    d->passCount++;
    d->sfx = 5;
    audioPlayVoice(V_PASS);
    if (d->passCount >= 2) {
        int leader = d->lastOwner;
        std::memset(d->action, 0, sizeof(d->action));
        clearSeatPlays(d);
        d->last.n = 0;
        d->last.combo.type = CMB_NONE;
        d->passCount = 0;
        d->turn = leader;
        d->aiTimer = 700;
    } else {
        d->turn = 1;
        d->aiTimer = 700 + (int)(rngNext(&d->rng) % 350);
    }
}

void ddzHint(Ddz *d)
{
    if (d->phase != DDZ_PLAY || d->turn != 0) return;
    ddzClearSelection(d);

    DdzPlay play;
    std::memset(&play, 0, sizeof(play));
    if (aiChoosePlay(d, 0, &play) && play.n > 0) {
        for (int k = 0; k < play.n; ++k) {
            for (int i = 0; i < d->counts[0]; ++i) {
                if (!d->selected[i] && d->hands[0][i].id == play.cards[k].id) {
                    d->selected[i] = 1;
                    ++d->selectedCount;
                    break;
                }
            }
        }
        char text[96];
        if (play.combo.type != CMB_NONE)
            std::snprintf(text, sizeof(text), "提示：%s", comboName(play.combo.type));
        else
            std::snprintf(text, sizeof(text), "提示：出一手好牌");
        setMessage(d, text);
    } else {
        setMessage(d, "提示：这手牌建议不要");
    }
    d->sfx = 6;
}

void ddzAiAct(Ddz *d)
{
    if (d->phase == DDZ_BID) {
        int bid = ddzAiBidValue(d, d->bidTurn);
        ddzBid(d, d->bidTurn, bid);
        return;
    }
    if (d->phase != DDZ_PLAY) return;

    DdzPlay play;
    std::memset(&play, 0, sizeof(play));
    if (aiChoosePlay(d, d->turn, &play) && play.n > 0) {
        if (!applyPlay(d, d->turn, play.cards, play.n)) {
            /* Should never happen; fall back to a pass. */
            ++d->aiErrors;
            d->action[d->turn] = 2;
            ++d->passCount;
            d->turn = (d->turn + 1) % 3;
            d->aiTimer = 700;
        }
    } else {
        d->action[d->turn] = 2;
        ++d->passCount;
        d->sfx = 5;
        audioPlayVoice(V_PASS);
        if (d->passCount >= 2) {
            int leader = d->lastOwner;
            std::memset(d->action, 0, sizeof(d->action));
            clearSeatPlays(d);
            d->last.n = 0;
            d->last.combo.type = CMB_NONE;
            d->passCount = 0;
            d->turn = leader;
            d->aiTimer = 700;
        } else {
            d->turn = (d->turn + 1) % 3;
            d->aiTimer = 700 + (int)(rngNext(&d->rng) % 350);
        }
    }
}

void ddzUpdate(Ddz *d, int dtMs)
{
    if (dtMs < 0) dtMs = 0;
    if (d->messageTimer > 0) {
        d->messageTimer -= dtMs;
        if (d->messageTimer < 0) d->messageTimer = 0;
    }
    if (d->aiTimer > 0) {
        d->aiTimer -= dtMs;
        if (d->aiTimer < 0) d->aiTimer = 0;
    }

    if (d->phase == DDZ_REDEAL) {
        d->redealTimer -= dtMs;
        if (d->redealTimer <= 0) ddzNewRound(d);
        return;
    }
    if (d->phase == DDZ_BID) {
        if (d->bidTurn != 0 && d->aiTimer == 0) ddzAiAct(d);
        return;
    }
    if (d->phase == DDZ_PLAY) {
        if (d->turn != 0 && d->aiTimer == 0) ddzAiAct(d);
    }
}
