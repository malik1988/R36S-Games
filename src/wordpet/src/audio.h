#ifndef R36S_WORDPET_AUDIO_H
#define R36S_WORDPET_AUDIO_H

bool audioInit(void);
void audioShutdown(void);
bool audioPlayWav(const unsigned char *data, int size);
void audioStop(void);

#endif
