#include <SDL.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "tetris.h"

struct TetrisAudio {
    SDL_AudioDeviceID dev;
    int sampleRate;
    int phase;
    int freqStep;
    int left;
    int total;
    int volume;
};

static void audioCallback(void *user, Uint8 *buf, int len)
{
    TetrisAudio *a = (TetrisAudio *)user;
    Sint16 *out = (Sint16 *)buf;
    int n = len / (int)sizeof(Sint16);
    int i;
    for (i = 0; i < n; ++i) {
        int sample;
        if (a->left <= 0 || a->total <= 0) {
            out[i] = 0;
            continue;
        }
        a->phase += a->freqStep;
        if (a->phase >= 65536) a->phase -= 65536;
        sample = (a->phase & 0x8000) ? a->volume : -a->volume;
        sample = sample * a->left / a->total;
        out[i] = (Sint16)sample;
        --a->left;
    }
}

TetrisAudio *audioCreate(void)
{
    SDL_AudioSpec want;
    SDL_AudioSpec have;
    TetrisAudio *a = (TetrisAudio *)calloc(1, sizeof(TetrisAudio));
    if (!a) return NULL;
    memset(&want, 0, sizeof(want));
    want.freq = 22050;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audioCallback;
    want.userdata = a;
    a->dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!a->dev) {
        free(a);
        return NULL;
    }
    a->sampleRate = have.freq;
    SDL_PauseAudioDevice(a->dev, 0);
    return a;
}

void audioDestroy(TetrisAudio *a)
{
    if (!a) return;
    if (a->dev) SDL_CloseAudioDevice(a->dev);
    free(a);
}

void audioPlay(TetrisAudio *a, TetrisSfx sfx, int param)
{
    int freq = 440;
    int ms = 80;
    int vol = 3000;
    if (!a || !a->dev) return;
    switch (sfx) {
    case TETRIS_SFX_MOVE: freq = 220; ms = 35; vol = 1800; break;
    case TETRIS_SFX_ROTATE: freq = 340; ms = 50; vol = 2200; break;
    case TETRIS_SFX_PLACE: freq = 150; ms = 90; vol = 2600; break;
    case TETRIS_SFX_CLEAR:
        freq = 480 + 120 * (param > 0 ? param - 1 : 0);
        ms = 180;
        vol = 3400;
        break;
    case TETRIS_SFX_TETRIS: freq = 880; ms = 380; vol = 3800; break;
    case TETRIS_SFX_HOLD: freq = 400; ms = 80; vol = 2200; break;
    case TETRIS_SFX_GAMEOVER: freq = 110; ms = 900; vol = 3200; break;
    case TETRIS_SFX_LEVELUP: freq = 990; ms = 400; vol = 3400; break;
    default: return;
    }
    a->freqStep = freq * 65536 / (a->sampleRate ? a->sampleRate : 22050);
    a->total = (a->sampleRate ? a->sampleRate : 22050) * ms / 1000;
    a->left = a->total;
    a->volume = vol;
    a->phase = 0;
}
