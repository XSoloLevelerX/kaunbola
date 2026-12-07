/* Minimal 16-bit PCM WAV reader (RIFF, little-endian). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kaunbola/core.h"

static uint32_t rd32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }

int kb_wav_read(const char *path, float **out, uint32_t *frames, uint16_t *channels, uint32_t *rate)
{
    unsigned char hdr[12], ck[8], fmt[16];
    uint16_t ch = 0, bits = 0;
    uint32_t sr = 0, bytes = 0;
    int have_fmt = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) goto bad;
    while (fread(ck, 1, 8, f) == 8) {
        uint32_t size = rd32(ck + 4);
        if (!memcmp(ck, "fmt ", 4)) {
            if (size < 16 || fread(fmt, 1, 16, f) != 16) goto bad;
            ch = rd16(fmt + 2); sr = rd32(fmt + 4); bits = rd16(fmt + 14); have_fmt = 1;
            fseek(f, (long)(size - 16 + (size & 1)), SEEK_CUR);
        } else if (!memcmp(ck, "data", 4)) {
            bytes = size;
            break;
        } else {
            fseek(f, (long)(size + (size & 1)), SEEK_CUR);
        }
    }
    if (!have_fmt || bits != 16 || ch == 0 || !bytes) goto bad;
    {
        uint32_t n = bytes / (2u * ch);
        unsigned char *raw = malloc((size_t)n * ch * 2);
        float *x = malloc((size_t)n * ch * sizeof(float));
        if (!raw || !x) { free(raw); free(x); goto bad; }
        n = (uint32_t)(fread(raw, 2u * ch, n, f));
        for (size_t i = 0; i < (size_t)n * ch; i++)
            x[i] = (int16_t)rd16(raw + 2 * i) / 32768.0f;
        free(raw);
        fclose(f);
        *out = x; *frames = n; *channels = ch; *rate = sr;
        return 0;
    }
bad:
    fclose(f);
    return -1;
}
