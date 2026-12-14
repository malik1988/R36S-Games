#ifndef R36S_GOMOKU_AUDIO_H
#define R36S_GOMOKU_AUDIO_H

bool audioInit(void);
void audioShutdown(void);

/* 1 stone placed, 2 win jingle, 3 lose jingle, 4 illegal move, 5 undo,
   6 hint ping. */
void audioPlay(int kind);

#endif
