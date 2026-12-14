#include "audio.h"

#include <SDL.h>

namespace {
SDL_AudioDeviceID gDevice = 0;
}

bool audioInit(void)
{
    if (SDL_WasInit(SDL_INIT_AUDIO)) return true;
    return SDL_InitSubSystem(SDL_INIT_AUDIO) == 0;
}

void audioStop(void)
{
    if (gDevice) {
        SDL_CloseAudioDevice(gDevice);
        gDevice = 0;
    }
}

bool audioPlayWav(const unsigned char *data, int size)
{
    audioStop();
    if (!data || size <= 0) return false;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !audioInit()) return false;

    SDL_RWops *ops = SDL_RWFromConstMem(data, size);
    if (!ops) return false;

    SDL_AudioSpec wavSpec;
    Uint8 *wavBuffer = nullptr;
    Uint32 wavLength = 0;
    if (!SDL_LoadWAV_RW(ops, 1, &wavSpec, &wavBuffer, &wavLength)) {
        return false;
    }

    SDL_AudioSpec desired = wavSpec;
    desired.callback = nullptr;
    desired.samples = 1024;
    SDL_AudioSpec obtained;
    gDevice = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained,
                                  SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    bool ok = false;
    if (gDevice) {
        ok = SDL_QueueAudio(gDevice, wavBuffer, wavLength) == 0;
        if (ok) SDL_PauseAudioDevice(gDevice, 0);
    }
    SDL_FreeWAV(wavBuffer);
    return ok;
}

void audioShutdown(void)
{
    audioStop();
}
