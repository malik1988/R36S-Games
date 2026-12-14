#include "audio.h"

#include "sfx_data.h"
#include "voice_data.h"

#include <SDL.h>

namespace {

const int AUDIO_RATE = 22050;
const int VOICE_COUNT_MIX = 6;

SDL_AudioDeviceID gDevice = 0;

struct Voice {
    const short *data;
    int samples;
    int pos;
};

Voice gVoices[VOICE_COUNT_MIX];

void audioCallback(void *userdata, Uint8 *stream, int len)
{
    (void)userdata;
    int samples = len / (int)sizeof(Sint16);
    if (samples > 1024) samples = 1024;
    int mix[1024];
    for (int i = 0; i < samples; ++i) mix[i] = 0;

    for (int v = 0; v < VOICE_COUNT_MIX; ++v) {
        Voice &vc = gVoices[v];
        if (vc.data == NULL) continue;
        int left = vc.samples - vc.pos;
        if (left > samples) left = samples;
        const short *src = vc.data + vc.pos;
        for (int i = 0; i < left; ++i) mix[i] += src[i];
        vc.pos += left;
        if (vc.pos >= vc.samples) vc.data = NULL;
    }

    Sint16 *out = (Sint16 *)stream;
    for (int i = 0; i < samples; ++i) {
        if (mix[i] > 32767) mix[i] = 32767;
        if (mix[i] < -32768) mix[i] = -32768;
        out[i] = (Sint16)mix[i];
    }
    for (int i = samples; i < len / (int)sizeof(Sint16); ++i) out[i] = 0;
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
        SDL_LockAudioDevice(gDevice);
        for (int i = 0; i < VOICE_COUNT_MIX; ++i) gVoices[i].data = NULL;
        SDL_UnlockAudioDevice(gDevice);
        SDL_CloseAudioDevice(gDevice);
        gDevice = 0;
    }
}

static void startClip(const SfxClip &clip)
{
    if (clip.data == NULL || clip.samples <= 0) return;
    SDL_LockAudioDevice(gDevice);
    int slot = 0;
    int bestProgress = -1;
    for (int i = 0; i < VOICE_COUNT_MIX; ++i) {
        if (gVoices[i].data == NULL) {
            slot = i;
            break;
        }
        int progress = gVoices[i].pos * 1000 / gVoices[i].samples;
        if (progress > bestProgress) {
            bestProgress = progress;
            slot = i;
        }
    }
    gVoices[slot].data = clip.data;
    gVoices[slot].samples = clip.samples;
    gVoices[slot].pos = 0;
    SDL_UnlockAudioDevice(gDevice);
}

/* kind: 1 card flick, 2 win, 3 lose, 4 error, 5 tick, 6 hint, 7 bomb,
   8 deal riffle, 9 fanfare (landlord / trump call). */
void audioPlay(int kind)
{
    if (gDevice == 0) return;
    if (kind < 1 || kind > SFX_COUNT) return;
    startClip(kSfxClips[kind]);
}

/* id: VoiceId enum. */
void audioPlayVoice(int id)
{
    if (gDevice == 0) return;
    if (id < 0 || id >= VOICE_COUNT) return;
    startClip(kVoiceClips[id]);
}
