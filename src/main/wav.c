// Not original: .wav files (wav.h).
#if defined(RE_ENHANCEMENTS) || defined(RE_EDITOR)
#include "main/wav.h"

#include <stdlib.h>
#include <string.h>

static uint32_t Le16(const uint8_t* p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t Le32(const uint8_t* p) { return Le16(p) | Le16(p + 2) << 16; }

// One value, -1 to 1.
static float Value(const uint8_t* p, uint32_t bytes, int isFloat)
{
    if (isFloat) {
        const uint32_t bits = Le32(p);
        float v;
        memcpy(&v, &bits, sizeof v);
        return v > 1.0f ? 1.0f : v >= -1.0f ? v : v < -1.0f ? -1.0f : 0.0f;     // the last: it is no number
    }
    if (bytes == 1)
        return ((float)p[0] - 128.0f) / 128.0f;
    uint32_t v = 0;
    for (uint32_t i = 0; i < bytes; i++)
        v |= (uint32_t)p[i] << (32 - 8 * (bytes - i));
    return (float)(int32_t)v / 2147483648.0f;
}

const char* wav_Read(const uint8_t* f, uint32_t size, WavSound* out)
{
    memset(out, 0, sizeof *out);
    if (size < 12 || memcmp(f, "RIFF", 4) != 0 || memcmp(f + 8, "WAVE", 4) != 0)
        return "it is not a .wav file";
    const uint8_t *format = NULL, *data = NULL;
    uint32_t dataSize = 0;
    for (uint32_t at = 12; size - at >= 8 && data == NULL;) {
        const uint32_t left = size - at - 8;
        uint32_t n = Le32(f + at + 4);
        if (memcmp(f + at, "data", 4) == 0) {
            data = f + at + 8;
            dataSize = n < left ? n : left;     // some programs leave the size open
        } else if (memcmp(f + at, "fmt ", 4) == 0 && n >= 16 && n <= left) {
            format = f + at + 8;
            if (Le16(format) == 0xfffe && n < 40)
                format = NULL;
        }
        if (n >= left)
            break;
        n += n & 1;
        at += 8 + n;
    }
    if (format == NULL || data == NULL)
        return "the .wav file is not whole";
    uint32_t kind = Le16(format), rate = Le32(format + 4);
    const uint32_t channels = Le16(format + 2), bits = Le16(format + 14), bytes = bits / 8;
    if (kind == 0xfffe)
        kind = Le16(format + 24);
    if (!(kind == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) && !(kind == 3 && bits == 32))
        return "the .wav file is compressed: save it as PCM, 16 bit";
    if (channels < 1 || channels > 8 || rate < 4000 || rate > 768000)
        return "the .wav file has a rate or a number of channels that cannot be played";
    uint32_t join = 1;                          // so many samples become one
    while (rate / join > 48000)
        join++;
    const uint32_t samples = dataSize / (channels * bytes) / join;
    rate /= join;
    if (samples == 0)
        return "the .wav file is empty";
    if (samples / rate >= WAV_MAX_SECONDS)
        return "the sound is longer than 3 minutes";
    int16_t* pcm = (int16_t*)malloc(samples * sizeof(int16_t));
    if (pcm == NULL)
        return "there is no memory for the sound";
    const uint32_t values = channels * join;
    for (uint32_t i = 0; i < samples; i++) {
        float sum = 0.0f;
        for (uint32_t k = 0; k < values; k++, data += bytes)
            sum += Value(data, bytes, kind == 3);
        const float v = sum / (float)values * 32768.0f;
        pcm[i] = (int16_t)(v >= 32767.0f ? 32767.0f : v < 0.0f ? v - 0.5f < -32768.0f ? -32768.0f : v - 0.5f : v + 0.5f);
    }
    *out = (WavSound){pcm, samples, rate};
    return NULL;
}
#endif
