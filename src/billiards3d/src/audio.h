#ifndef R36S_AUDIO_H
#define R36S_AUDIO_H

bool audioInit(void);
void audioShutdown(void);
void audioPlay(int kind); /* 1 collide, 2 pocket, 3 win, 4 cue, 5 lose, 6 cushion */

#endif
