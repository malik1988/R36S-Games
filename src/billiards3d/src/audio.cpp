#include "audio.h"

#include <SDL.h>

#include <cmath>

namespace {
const int AUDIO_RATE = 22050;
const int VOICE_COUNT = 4;
const double PI = 3.14159265358979323846;

SDL_AudioDeviceID gDevice = 0;
unsigned gNoiseState = 0x2545F491u;

/* one voice per concurrent sound: ball click, pocket, cue thump, cushion,
   win/lose jingle. A small synth keeps the binary dependency free. */
struct Voice {
    double phase;
    double freqFrom;
    double freqTo;
    int kind;
    int total;
    int left;
};
Voice gVoices[VOICE_COUNT];

double voiceFrequency(const Voice &v, double t)
{
    switch (v.kind) {
    case 3: {
        static const double notes[4] = {523.25, 659.25, 783.99, 1046.50};
        int idx = (int)(t * 4.0);
        if (idx > 3) idx = 3;
        return notes[idx];
    }
    case 5: {
        static const double notes[4] = {392.00, 329.63, 261.63, 196.00};
        int idx = (int)(t * 4.0);
        if (idx > 3) idx = 3;
        return notes[idx];
    }
    default:
        return v.freqFrom + (v.freqTo - v.freqFrom) * t;
    }
}

double voiceEnvelope(int kind, double t)
{
    switch (kind) {
    case 1:
    case 4:
    case 6:
        return (1.0 - t) * (1.0 - t);
    default:
        return 1.0 - t;
    }
}

double voiceAmplitude(int kind)
{
    switch (kind) {
    case 1: return 7000.0;
    case 2: return 11000.0;
    case 4: return 13000.0;
    case 6: return 9000.0;
    default: return 10000.0;
    }
}

void audioCallback(void *userdata, Uint8 *stream, int len)
{
    (void)userdata;
    Sint16 *out = (Sint16 *)stream;
    int samples = len / (int)sizeof(Sint16);
    for (int i = 0; i < samples; ++i) {
        double mix = 0.0;
        for (int v = 0; v < VOICE_COUNT; ++v) {
            Voice &vc = gVoices[v];
            if (vc.left <= 0 || vc.total <= 0) continue;
            double t = 1.0 - (double)vc.left / (double)vc.total;
            if (t < 0.0) t = 0.0;
            double freq = voiceFrequency(vc, t);
            vc.phase += 2.0 * PI * freq / AUDIO_RATE;
            if (vc.phase > 2.0 * PI) vc.phase -= 2.0 * PI;
            double s = std::sin(vc.phase);
            if (vc.kind == 1 || vc.kind == 4) {
                gNoiseState = gNoiseState * 1664525u + 1013904223u;
                double n = (double)((gNoiseState >> 9) & 0xffffu) / 32768.0 - 1.0;
                s = s * 0.6 + n * 0.4;
            }
            mix += s * voiceAmplitude(vc.kind) * voiceEnvelope(vc.kind, t);
            --vc.left;
        }
        if (mix > 32767.0) mix = 32767.0;
        if (mix < -32768.0) mix = -32768.0;
        out[i] = (Sint16)mix;
    }
}
} // namespace

bool audioInit(void)
{
    if (gDevice != 0) return true;
    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = AUDIO_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audioCallback;
    SDL_AudioSpec have;
    gDevice = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (gDevice == 0) return false;
    SDL_PauseAudioDevice(gDevice, 0);
    return true;
}

void audioShutdown(void)
{
    if (gDevice != 0) {
        SDL_CloseAudioDevice(gDevice);
        gDevice = 0;
    }
}

/* 1 ball/ball click, 2 pocket, 3 win jingle, 4 cue strike, 5 lose jingle,
   6 cushion thump. */
void audioPlay(int kind)
{
    if (gDevice == 0) return;
    SDL_LockAudioDevice(gDevice);
    int slot = 0;
    int bestLeft = 0x7fffffff;
    for (int i = 0; i < VOICE_COUNT; ++i) {
        if (gVoices[i].left <= 0) {
            slot = i;
            break;
        }
        if (gVoices[i].left < bestLeft) {
            bestLeft = gVoices[i].left;
            slot = i;
        }
    }
    Voice &v = gVoices[slot];
    v.phase = 0.0;
    v.kind = kind;
    switch (kind) {
    case 1:
        v.freqFrom = 1100.0;
        v.freqTo = 700.0;
        v.total = (int)(AUDIO_RATE * 0.05);
        break;
    case 2:
        v.freqFrom = 640.0;
        v.freqTo = 250.0;
        v.total = (int)(AUDIO_RATE * 0.22);
        break;
    case 4:
        v.freqFrom = 240.0;
        v.freqTo = 110.0;
        v.total = (int)(AUDIO_RATE * 0.10);
        break;
    case 6:
        v.freqFrom = 180.0;
        v.freqTo = 90.0;
        v.total = (int)(AUDIO_RATE * 0.07);
        break;
    case 3:
    case 5:
        v.freqFrom = 440.0;
        v.freqTo = 440.0;
        v.total = (int)(AUDIO_RATE * 0.55);
        break;
    default:
        v.freqFrom = 440.0;
        v.freqTo = 440.0;
        v.total = (int)(AUDIO_RATE * 0.09);
        break;
    }
    v.left = v.total;
    SDL_UnlockAudioDevice(gDevice);
}
