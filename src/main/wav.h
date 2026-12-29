// Not original: reads a .wav file (RE_ENHANCEMENTS: the sounds of mods; RE_EDITOR: their preview). Works on the file in memory, no
// system calls: Linux and Windows.
#ifndef MAIN_WAV_H
#define MAIN_WAV_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { WAV_MAX_SECONDS = 180 };

typedef struct WavSound {
    int16_t* pcm;               // one channel, malloc'd
    uint32_t samples, rate;     // 4000 to 48000 a second
} WavSound;

// PCM of 8, 16, 24 or 32 bits or floats of 32 bits. More channels become one, a higher rate is divided. NULL, or what is wrong.
const char* wav_Read(const uint8_t* file, uint32_t size, WavSound* out);

#ifdef __cplusplus
}
#endif

#endif
