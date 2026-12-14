#include "sj.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace {

const char *SJ_NAMES[4] = {"你", "西家", "北家", "东家"};

void setMessage(Sj *s, const char *text)
{
    std::snprintf(s->message, sizeof(s->message), "%s", text);
    s->messageTimer = 2400;
}

int sortKey(const Sj *s, Card c)
{
    bool trump = sjIsTrump(s, c);
    int group = trump ? 5 : (3 - cardSuit(c));
    int value = trump ? sjTrumpValue(s, c) : cardRank(c);
    return group * 1000 + value * 10 + (3 - cardSuit(c));
}

void sortHand(Sj *s, int seat)
{
    std::sort(s->hands[seat], s->hands[seat] + s->counts[seat],
              [s](Card a, Card b) {
                  int ka = sortKey(s, a);
                  int kb = sortKey(s, b);
                  if (ka != kb) return ka > kb;
                  return a.id < b.id;
              });
}

void sortAllHands(Sj *s)
{
    for (int i = 0; i < 4; ++i) sortHand(s, i);
}

bool hasLevelCardOfSuit(const Sj *s, int seat, int suit)
{
    for (int i = 0; i < s->counts[seat]; ++i) {
        Card c = s->hands[seat][i];
        if (cardSuit(c) == suit && cardRank(c) == s->levelRank) return true;
    }
    return false;
}

int countSuit(const Sj *s, int seat, int suit)
{
    int n = 0;
    for (int i = 0; i < s->counts[seat]; ++i)
        if (cardSuit(s->hands[seat][i]) == suit) ++n;
    return n;
}

int countJokers(const Sj *s, int seat)
{
    int n = 0;
    for (int i = 0; i < s->counts[seat]; ++i)
        if (cardIsJoker(s->hands[seat][i])) ++n;
    return n;
}

int aiDeclareSuit(const Sj *s, int seat)
{
    int bestSuit = -1;
    int bestScore = -1;
    int jokers = countJokers(s, seat);
    for (int suit = 0; suit < 4; ++suit) {
        if (!hasLevelCardOfSuit(s, seat, suit)) continue;
        int n = countSuit(s, seat, suit);
        if (n < 6) continue;
        int score = n * 2 + jokers * 3;
        bool strong = (n >= 8) || (n >= 6 && jokers >= 2);
        if (!strong) continue;
        if (score > bestScore) {
            bestScore = score;
            bestSuit = suit;
        }
    }
    return bestSuit;
}

int buryScore(const Sj *s, Card c)
{
    if (cardIsJoker(c)) return 2000;
    if (cardRank(c) == s->levelRank) return 1800;
    if (sjIsTrump(s, c)) return 1600;
    int score = cardRank(c);
    int len = countSuit(s, s->dealerSeat, cardSuit(c));
    score += len * 3;
    if (sjCardPoints(c) > 0) score -= 2;
    return score;
}

struct BuryPick {
    int score;
    int index;
};

bool pickBury(const Sj *s, int seat, unsigned char *flags)
{
    BuryPick picks[SJ_MAX_HAND];
    int n = s->counts[seat];
    for (int i = 0; i < n; ++i) {
        picks[i].score = buryScore(s, s->hands[seat][i]);
        picks[i].index = i;
    }
    std::sort(picks, picks + n, [](const BuryPick &a, const BuryPick &b) {
        if (a.score != b.score) return a.score < b.score;
        return a.index < b.index;
    });
    std::memset(flags, 0, SJ_MAX_HAND);
    for (int i = 0; i < 8 && i < n; ++i) flags[picks[i].index] = 1;
    return n >= 8;
}

void applyBury(Sj *s, int seat, const unsigned char *flags)
{
    Card buried[8];
    int bn = 0;
    int w = 0;
    for (int i = 0; i < s->counts[seat]; ++i) {
        if (flags[i]) {
            if (bn < 8) buried[bn++] = s->hands[seat][i];
        } else {
            s->hands[seat][w++] = s->hands[seat][i];
        }
    }
    s->counts[seat] = w;
    s->bottomCount = bn;
    for (int i = 0; i < bn; ++i) s->bottom[i] = buried[i];

    s->phase = SJ_PLAY;
    s->leader = s->dealerSeat;
    s->turn = s->leader;
    std::memset(s->played, 0, sizeof(s->played));
    s->trickPoints = 0;
    s->selectedCount = 0;
    std::memset(s->selected, 0, sizeof(s->selected));
    s->cursor = 0;
    s->aiTimer = s->leader == 0 ? 0 : 600;
    s->sfx = 5;
    setMessage(s, "扣底完成，庄家先出牌");
}

void beginBury(Sj *s)
{
    /* The dealer picks up the eight bottom cards first, then buries eight
       from the 33-card hand, so every player ends up with 25 cards. */
    for (int i = 0; i < s->bottomCount; ++i) {
        if (s->counts[s->dealerSeat] < SJ_MAX_HAND)
            s->hands[s->dealerSeat][s->counts[s->dealerSeat]++] = s->bottom[i];
    }
    s->bottomCount = 0;
    sortHand(s, s->dealerSeat);

    s->phase = SJ_BURY;
    s->declOptionCount = 0;
    s->selectedCount = 0;
    std::memset(s->selected, 0, sizeof(s->selected));
    s->cursor = 0;
    s->aiTimer = s->dealerSeat == 0 ? 0 : 700;
    char text[96];
    std::snprintf(text, sizeof(text), "庄家 %s 拿起底牌，扣 8 张",
                  SJ_NAMES[s->dealerSeat]);
    setMessage(s, text);
}

void advanceDeclare(Sj *s);

void declareSuit(Sj *s, int seat, int suit)
{
    s->trumpSuit = suit;
    s->declarerSeat = seat;
    sortAllHands(s);
    char text[96];
    std::snprintf(text, sizeof(text), "%s 亮 %s 为主", SJ_NAMES[seat],
                  suitName(suit));
    setMessage(s, text);
    s->sfx = 9;
    beginBury(s);
}

void buildHumanDeclOptions(Sj *s)
{
    s->declOptionCount = 0;
    for (int suit = 0; suit < 4; ++suit) {
        if (hasLevelCardOfSuit(s, 0, suit))
            s->declOptions[s->declOptionCount++] = suit;
    }
    s->declOptions[s->declOptionCount++] = -1;
    s->declCursor = 0;
}

void advanceDeclare(Sj *s)
{
    ++s->declareStep;
    if (s->declareStep >= 4) {
        s->trumpSuit = 4;
        s->declarerSeat = -1;
        beginBury(s);
        setMessage(s, "四人都不亮主，本局无主");
        return;
    }
    int seat = (s->dealerSeat + s->declareStep) % 4;
    s->declCurrentSeat = seat;
    if (seat == 0) {
        buildHumanDeclOptions(s);
        s->aiTimer = 0;
    } else {
        s->aiTimer = 550;
    }
}

void settle(Sj *s)
{
    int dealerTeam = sjTeamOf(s->dealerSeat);
    int defTeam = 1 - dealerTeam;
    int pts = s->defensePoints;
    int winTeam;
    int delta;
    if (pts >= 80) {
        winTeam = defTeam;
        delta = pts >= 160 ? 3 : pts >= 120 ? 2 : 1;
    } else {
        winTeam = dealerTeam;
        delta = pts == 0 ? 3 : pts < 40 ? 2 : 1;
    }

    s->lastWinTeam = winTeam;
    s->lastDelta = delta;
    s->lastPoints = pts;
    int level = s->teamLevel[winTeam] + delta;
    s->teamLevel[winTeam] = level;
    if (level > 14) {
        s->teamLevel[winTeam] = 14;
        s->matchOver = 1;
        s->winnerTeam = winTeam;
        setMessage(s, winTeam == 0 ? "我方过 A，赢得比赛" : "对方过 A，我方失利");
    } else {
        s->matchOver = 0;
        if (winTeam != dealerTeam) s->dealerSeat = (s->dealerSeat + 1) % 4;
        setMessage(s, winTeam == 0 ? "我方升级，继续坐庄" : "对方升级，我方下台");
    }

    s->phase = SJ_OVER;
    s->revealBottom = 1;
    s->sfx = winTeam == 0 ? 2 : 3;
}

void finishTrickHold(Sj *s)
{
    ++s->tricksPlayed;
    bool done = true;
    for (int i = 0; i < 4; ++i)
        if (s->counts[i] > 0) done = false;
    if (done) {
        settle(s);
        return;
    }

    s->leader = s->trickWinner;
    s->turn = s->leader;
    s->phase = SJ_PLAY;
    std::memset(s->played, 0, sizeof(s->played));
    s->trickPoints = 0;
    s->cursor = 0;
    s->aiTimer = s->leader == 0 ? 0 : 550;
}

bool playCard(Sj *s, int seat, int index)
{
    if (s->phase != SJ_PLAY || s->turn != seat) return false;
    if (index < 0 || index >= s->counts[seat]) return false;
    if (!sjLegalCard(s, seat, index)) {
        int cat = sjLedCategory(s);
        if (cat == 4) setMessage(s, "本墩必须跟主牌");
        else if (cat >= 0) {
            char text[96];
            std::snprintf(text, sizeof(text), "本墩必须跟%s", suitName(cat));
            setMessage(s, text);
        }
        s->sfx = 4;
        return false;
    }

    s->trick[seat] = s->hands[seat][index];
    s->played[seat] = 1;
    for (int i = index; i + 1 < s->counts[seat]; ++i)
        s->hands[seat][i] = s->hands[seat][i + 1];
    --s->counts[seat];
    if (s->cursor >= s->counts[seat] && s->counts[seat] > 0)
        s->cursor = s->counts[seat] - 1;
    if (s->counts[seat] == 0) s->cursor = 0;
    s->sfx = 1;

    int playedCount = 0;
    for (int i = 0; i < 4; ++i) playedCount += s->played[i] ? 1 : 0;
    if (playedCount < 4) {
        s->message[0] = '\0';
        s->messageTimer = 0;
        s->turn = (seat + 1) % 4;
        s->aiTimer = s->turn == 0 ? 0 : 450;
        return true;
    }

    int winner = s->leader;
    for (int i = 0; i < 4; ++i) {
        if (i == s->leader || !s->played[i]) continue;
        if (sjCardBetter(s, s->trick[i], s->trick[winner])) winner = i;
    }
    int pts = 0;
    for (int i = 0; i < 4; ++i) pts += sjCardPoints(s->trick[i]);
    s->trickWinner = winner;
    s->trickPoints = pts;
    if (sjTeamOf(winner) != sjTeamOf(s->dealerSeat)) s->defensePoints += pts;

    char text[96];
    if (pts > 0)
        std::snprintf(text, sizeof(text), "%s 赢墩，得 %d 分", SJ_NAMES[winner], pts);
    else
        std::snprintf(text, sizeof(text), "%s 赢墩", SJ_NAMES[winner]);
    setMessage(s, text);
    s->phase = SJ_TRICK_HOLD;
    s->holdTimer = 950;
    s->sfx = 5;
    return true;
}

int dumpScore(const Sj *s, Card c)
{
    int score = sjIsTrump(s, c) ? 50 + sjTrumpValue(s, c) / 10 : cardRank(c);
    if (sjCardPoints(c) > 0) score += 25;
    if (cardIsJoker(c)) score += 100;
    return score;
}

int winScore(const Sj *s, Card c)
{
    return sjIsTrump(s, c) ? 20 + sjTrumpValue(s, c) / 10 : cardRank(c);
}

int aiChooseCard(const Sj *s, int seat)
{
    int legal[SJ_MAX_HAND];
    int ln = 0;
    for (int i = 0; i < s->counts[seat]; ++i)
        if (sjLegalCard(s, seat, i)) legal[ln++] = i;
    if (ln == 0) return -1;

    bool leading = !s->played[s->leader];
    if (leading) {
        int suitCount[5] = {0, 0, 0, 0, 0};
        for (int i = 0; i < s->counts[seat]; ++i) {
            Card c = s->hands[seat][i];
            if (sjIsTrump(s, c)) ++suitCount[4];
            else ++suitCount[cardSuit(c)];
        }
        int best = legal[0];
        int bestScore = -1000000;
        for (int k = 0; k < ln; ++k) {
            Card c = s->hands[seat][legal[k]];
            int score;
            if (sjIsTrump(s, c))
                score = 10 + sjTrumpValue(s, c) / 10;
            else
                score = 40 + suitCount[cardSuit(c)] * 8 + cardRank(c);
            if (sjCardPoints(c) > 0) score -= 8;
            if (score > bestScore) {
                bestScore = score;
                best = legal[k];
            }
        }
        return best;
    }

    int winSeat = -1;
    Card bestCard;
    for (int i = 0; i < 4; ++i) {
        if (!s->played[i]) continue;
        if (winSeat < 0 || sjCardBetter(s, s->trick[i], bestCard)) {
            winSeat = i;
            bestCard = s->trick[i];
        }
    }

    bool partnerWinning = winSeat >= 0 && sjTeamOf(winSeat) == sjTeamOf(seat);
    if (partnerWinning) {
        int best = legal[0];
        int bestScore = 1000000;
        for (int k = 0; k < ln; ++k) {
            Card c = s->hands[seat][legal[k]];
            int score = dumpScore(s, c);
            if (score < bestScore) {
                bestScore = score;
                best = legal[k];
            }
        }
        return best;
    }

    int best = -1;
    int bestScore = 1000000;
    for (int k = 0; k < ln; ++k) {
        Card c = s->hands[seat][legal[k]];
        if (!sjCardBetter(s, c, bestCard)) continue;
        int score = winScore(s, c);
        if (score < bestScore) {
            bestScore = score;
            best = legal[k];
        }
    }
    if (best >= 0) return best;

    best = legal[0];
    bestScore = 1000000;
    for (int k = 0; k < ln; ++k) {
        Card c = s->hands[seat][legal[k]];
        int score = dumpScore(s, c);
        if (score < bestScore) {
            bestScore = score;
            best = legal[k];
        }
    }
    return best;
}

} // namespace

const char *sjSeatName(int seat)
{
    return (seat >= 0 && seat < 4) ? SJ_NAMES[seat] : "?";
}

int sjTeamOf(int seat)
{
    return seat % 2;
}

bool sjIsTrump(const Sj *s, Card c)
{
    if (cardIsJoker(c)) return true;
    if (cardRank(c) == s->levelRank) return true;
    if (s->trumpSuit >= 0 && s->trumpSuit <= 3 && cardSuit(c) == s->trumpSuit)
        return true;
    return false;
}

int sjTrumpValue(const Sj *s, Card c)
{
    int r = cardRank(c);
    if (r == 17) return 100;
    if (r == 16) return 90;
    if (r == s->levelRank) {
        if (s->trumpSuit >= 0 && s->trumpSuit <= 3 &&
            cardSuit(c) == s->trumpSuit)
            return 81;
        return 80;
    }
    return r;
}

bool sjCardBetter(const Sj *s, Card a, Card b)
{
    bool ta = sjIsTrump(s, a);
    bool tb = sjIsTrump(s, b);
    if (ta != tb) return ta;
    if (ta) return sjTrumpValue(s, a) > sjTrumpValue(s, b);
    if (cardSuit(a) != cardSuit(b)) return false;
    return cardRank(a) > cardRank(b);
}

int sjCardPoints(Card c)
{
    int r = cardRank(c);
    if (r == 5) return 5;
    if (r == 10) return 10;
    if (r == 13) return 10;
    return 0;
}

int sjLedCategory(const Sj *s)
{
    if (!s->played[s->leader]) return -1;
    Card c = s->trick[s->leader];
    return sjIsTrump(s, c) ? 4 : cardSuit(c);
}

bool sjLegalCard(const Sj *s, int seat, int handIndex)
{
    if (s->phase != SJ_PLAY) return false;
    if (handIndex < 0 || handIndex >= s->counts[seat]) return false;
    int cat = sjLedCategory(s);
    if (cat < 0) return true;

    bool hasCat = false;
    for (int i = 0; i < s->counts[seat]; ++i) {
        Card c = s->hands[seat][i];
        bool match = cat == 4 ? sjIsTrump(s, c) : cardSuit(c) == cat;
        if (match) hasCat = true;
    }
    if (!hasCat) return true;

    Card c = s->hands[seat][handIndex];
    return cat == 4 ? sjIsTrump(s, c) : cardSuit(c) == cat;
}

void sjNewMatch(Sj *s, unsigned seed)
{
    std::memset(s, 0, sizeof(*s));
    s->rng = seed ? seed : 0x5EED2026u;
    s->teamLevel[0] = 2;
    s->teamLevel[1] = 2;
    s->dealerSeat = 0;
    s->trumpSuit = -1;
    s->declarerSeat = -1;
    s->phase = SJ_DECLARE;
    s->winnerTeam = -1;
    sjNewRound(s);
}

void sjNewRound(Sj *s)
{
    Card deck[108];
    deck108(deck);
    shuffleCards(deck, 108, &s->rng);

    s->levelRank = s->teamLevel[sjTeamOf(s->dealerSeat)];

    for (int seat = 0; seat < 4; ++seat) {
        s->counts[seat] = 25;
        for (int i = 0; i < 25; ++i)
            s->hands[seat][i] = deck[seat * 25 + i];
        sortHand(s, seat);
    }
    for (int i = 0; i < 8; ++i) s->bottom[i] = deck[100 + i];
    s->bottomCount = 8;

    s->trumpSuit = -1;
    s->declarerSeat = -1;
    s->declareStep = 0;
    s->declCurrentSeat = s->dealerSeat;
    s->declOptionCount = 0;
    s->declCursor = 0;
    s->phase = SJ_DECLARE;

    s->turn = 0;
    s->leader = 0;
    std::memset(s->played, 0, sizeof(s->played));
    s->trickPoints = 0;
    s->defensePoints = 0;
    s->tricksPlayed = 0;
    s->trickWinner = -1;
    s->holdTimer = 0;
    s->cursor = 0;
    s->selectedCount = 0;
    std::memset(s->selected, 0, sizeof(s->selected));
    s->message[0] = '\0';
    s->messageTimer = 0;
    s->sfx = 8;
    s->lastWinTeam = -1;
    s->lastDelta = 0;
    s->lastPoints = 0;
    s->matchOver = 0;
    s->revealBottom = 0;
    ++s->roundNo;

    char text[96];
    std::snprintf(text, sizeof(text), "打 %s，从 %s 开始亮主",
                  rankText(s->levelRank), SJ_NAMES[s->declCurrentSeat]);
    setMessage(s, text);

    if (s->declCurrentSeat == 0) {
        buildHumanDeclOptions(s);
        s->aiTimer = 0;
    } else {
        s->aiTimer = 550;
    }
}

void sjDeclCursorMove(Sj *s, int dir)
{
    if (s->phase != SJ_DECLARE || s->declOptionCount <= 0) return;
    s->declCursor = (s->declCursor + (dir >= 0 ? 1 : s->declOptionCount - 1)) %
                    s->declOptionCount;
}

bool sjHumanDeclare(Sj *s)
{
    if (s->phase != SJ_DECLARE || s->declCurrentSeat != 0) return false;
    if (s->declOptionCount <= 0) return false;
    int option = s->declOptions[s->declCursor];
    if (option < 0) {
        setMessage(s, "你不亮主");
        advanceDeclare(s);
        return true;
    }
    declareSuit(s, 0, option);
    return true;
}

void sjMoveCursor(Sj *s, int delta)
{
    if (s->counts[0] <= 0) {
        s->cursor = 0;
        return;
    }
    s->cursor += delta;
    if (s->cursor < 0) s->cursor = 0;
    if (s->cursor >= s->counts[0]) s->cursor = s->counts[0] - 1;
}

void sjJumpCursor(Sj *s, int delta)
{
    sjMoveCursor(s, delta);
}

bool sjPlayHumanCard(Sj *s)
{
    if (s->phase != SJ_PLAY || s->turn != 0) return false;
    return playCard(s, 0, s->cursor);
}

void sjHint(Sj *s)
{
    if (s->phase != SJ_PLAY || s->turn != 0) return;
    int idx = aiChooseCard(s, 0);
    if (idx >= 0) {
        s->cursor = idx;
        setMessage(s, "提示：光标已移到建议的牌");
    } else {
        setMessage(s, "提示：没有可出的牌");
    }
    s->sfx = 6;
}

void sjBuryToggle(Sj *s)
{
    if (s->phase != SJ_BURY || s->dealerSeat != 0) return;
    if (s->cursor < 0 || s->cursor >= s->counts[0]) return;
    if (!s->selected[s->cursor] && s->selectedCount >= 8) {
        setMessage(s, "最多只能扣 8 张");
        s->sfx = 4;
        return;
    }
    s->selected[s->cursor] = s->selected[s->cursor] ? 0 : 1;
    s->selectedCount += s->selected[s->cursor] ? 1 : -1;
    s->sfx = 5;
}

void sjBuryClear(Sj *s)
{
    if (s->phase != SJ_BURY) return;
    s->selectedCount = 0;
    std::memset(s->selected, 0, sizeof(s->selected));
}

bool sjBuryConfirm(Sj *s)
{
    if (s->phase != SJ_BURY || s->dealerSeat != 0) return false;
    if (s->selectedCount != 8) {
        setMessage(s, "请正好选 8 张扣底");
        s->sfx = 4;
        return false;
    }
    applyBury(s, 0, s->selected);
    return true;
}

bool sjAiBury(Sj *s)
{
    if (s->phase != SJ_BURY) return false;
    unsigned char flags[SJ_MAX_HAND];
    if (!pickBury(s, s->dealerSeat, flags)) return false;
    applyBury(s, s->dealerSeat, flags);
    return true;
}

bool sjHumanTurn(const Sj *s)
{
    if (s->phase == SJ_DECLARE) return s->declCurrentSeat == 0;
    if (s->phase == SJ_BURY) return s->dealerSeat == 0;
    if (s->phase == SJ_PLAY) return s->turn == 0;
    return false;
}

void sjAiAct(Sj *s)
{
    if (s->phase == SJ_DECLARE) {
        int seat = s->declCurrentSeat;
        int suit = aiDeclareSuit(s, seat);
        if (suit >= 0) {
            declareSuit(s, seat, suit);
        } else {
            char text[96];
            std::snprintf(text, sizeof(text), "%s 不亮", SJ_NAMES[seat]);
            setMessage(s, text);
            advanceDeclare(s);
        }
        return;
    }

    if (s->phase == SJ_BURY) {
        sjAiBury(s);
        return;
    }

    if (s->phase == SJ_PLAY) {
        int idx = aiChooseCard(s, s->turn);
        if (idx >= 0) playCard(s, s->turn, idx);
    }
}

void sjUpdate(Sj *s, int dtMs)
{
    if (dtMs < 0) dtMs = 0;
    if (s->messageTimer > 0) {
        s->messageTimer -= dtMs;
        if (s->messageTimer < 0) s->messageTimer = 0;
    }
    if (s->aiTimer > 0) {
        s->aiTimer -= dtMs;
        if (s->aiTimer < 0) s->aiTimer = 0;
    }

    if (s->phase == SJ_DECLARE) {
        if (s->declCurrentSeat == 0) {
            if (s->declOptionCount <= 1) {
                if (s->aiTimer == 0) {
                    setMessage(s, "你没有级牌，自动不亮");
                    advanceDeclare(s);
                }
            }
        } else if (s->aiTimer == 0) {
            sjAiAct(s);
        }
        return;
    }

    if (s->phase == SJ_BURY) {
        if (s->dealerSeat != 0 && s->aiTimer == 0) sjAiBury(s);
        return;
    }

    if (s->phase == SJ_PLAY) {
        if (s->turn != 0 && s->aiTimer == 0) sjAiAct(s);
        return;
    }

    if (s->phase == SJ_TRICK_HOLD) {
        s->holdTimer -= dtMs;
        if (s->holdTimer <= 0) finishTrickHold(s);
    }
}
