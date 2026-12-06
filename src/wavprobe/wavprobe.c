/*
 * wavprobe: read a 16-bit PCM WAV and print its channel count, rate, frame
 * count and per-channel RMS. Day-1 check that 4-channel cabin audio can be
 * read inside QNX. Plain C99 + POSIX, so it builds with qcc and with cc.
 *
 *   wavprobe <file.wav>
 * Exit 0 on success, 1 on a bad file.
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MAX_CH 16

static uint32_t rd32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t rd16(const unsigned char *p) { return (uint16_t)(p[0] | p[1] << 8); }

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s file.wav\n", argv[0]);
        return 1;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 1; }

    unsigned char hdr[12], ck[8], fmt[16];
    if (fread(hdr, 1, 12, f) != 12 || memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
        fprintf(stderr, "not a RIFF/WAVE file\n");
        return 1;
    }
    uint16_t channels = 0, bits = 0;
    uint32_t rate = 0, data_bytes = 0;
    int have_fmt = 0;
    while (fread(ck, 1, 8, f) == 8) {
        uint32_t size = rd32(ck + 4);
        if (!memcmp(ck, "fmt ", 4)) {
            if (size < 16 || fread(fmt, 1, 16, f) != 16) { fprintf(stderr, "bad fmt chunk\n"); return 1; }
            channels = rd16(fmt + 2);
            rate = rd32(fmt + 4);
            bits = rd16(fmt + 14);
            have_fmt = 1;
            fseek(f, (long)(size - 16 + (size & 1)), SEEK_CUR);
        } else if (!memcmp(ck, "data", 4)) {
            data_bytes = size;
            break;
        } else {
            fseek(f, (long)(size + (size & 1)), SEEK_CUR);
        }
    }
    if (!have_fmt || !data_bytes || bits != 16 || channels == 0 || channels > MAX_CH) {
        fprintf(stderr, "need 16-bit PCM with 1..%d channels (got ch=%u bits=%u)\n", MAX_CH, channels, bits);
        return 1;
    }

    double sumsq[MAX_CH] = {0};
    uint32_t frames = 0;
    int16_t buf[MAX_CH];
    while (frames < data_bytes / (2u * channels) && fread(buf, 2, channels, f) == channels) {
        for (int c = 0; c < channels; c++) {
            unsigned char *b = (unsigned char *)&buf[c];
            int16_t s = (int16_t)rd16(b); /* WAV is little-endian on every host */
            sumsq[c] += (double)s * s;
        }
        frames++;
    }
    fclose(f);

    printf("channels=%u rate=%u bits=%u frames=%u seconds=%.2f\n",
           channels, rate, bits, frames, rate ? (double)frames / rate : 0.0);
    for (int c = 0; c < channels; c++)
        printf("ch%d_rms_dbfs=%.1f\n", c + 1,
               frames ? 20.0 * log10(sqrt(sumsq[c] / frames) / 32768.0 + 1e-12) : -240.0);
    return 0;
}
