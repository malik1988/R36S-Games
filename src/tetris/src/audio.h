#ifndef AUDIO_H
#define AUDIO_H

#include "tetris.h"

typedef struct TetrisAudio TetrisAudio;

TetrisAudio *audioCreate(void);
void audioDestroy(TetrisAudio *a);
void audioPlay(TetrisAudio *a, TetrisSfx sfx, int param);

#endif
