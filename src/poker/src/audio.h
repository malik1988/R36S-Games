#ifndef R36S_GOMOKU_AUDIO_H
#define R36S_GOMOKU_AUDIO_H

bool audioInit(void);
void audioShutdown(void);

/* Pre-generated clips (see tools/gen_sfx.py): 1 card flick, 2 win,
   3 lose, 4 error, 5 tick, 6 hint, 7 bomb, 8 deal riffle, 9 fanfare. */
void audioPlay(int kind);

/* Spoken call phrases (SAPI TTS, tools/gen_voice.*). */
enum VoiceId {
    V_PASS = 0,
    V_NOBID,
    V_BID1,
    V_BID2,
    V_BID3,
    V_LORD,
    V_SINGLE_3, V_SINGLE_4, V_SINGLE_5, V_SINGLE_6, V_SINGLE_7,
    V_SINGLE_8, V_SINGLE_9, V_SINGLE_10, V_SINGLE_J, V_SINGLE_Q,
    V_SINGLE_K, V_SINGLE_A, V_SINGLE_2,
    V_SINGLE_JOKER_S, V_SINGLE_JOKER_B,
    V_PAIR_3, V_PAIR_4, V_PAIR_5, V_PAIR_6, V_PAIR_7, V_PAIR_8,
    V_PAIR_9, V_PAIR_10, V_PAIR_J, V_PAIR_Q, V_PAIR_K, V_PAIR_A,
    V_PAIR_2,
    V_STRAIGHT, V_PAIR_STRAIGHT, V_PLANE, V_BOMB, V_ROCKET,
    VOICE_COUNT
};
void audioPlayVoice(int id);

#endif
