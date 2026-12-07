/*
 * origin: works out where an utterance came from and tells the authority.
 *
 *   origin <mics.wav> [ref.wav]
 *
 * mics.wav: 4-channel 16 kHz (headliner mics). ref.wav: what the media
 * process sent to the speakers (omit when nothing was playing).
 *
 * On QNX this process runs as secpol type origin_t (or with the GID named by
 * SECPOL_voiceauth_assert_origin_GID when no policy is loaded). It is the only
 * process the authority accepts VA_DCMD_ASSERT_ORIGIN from. On the host it
 * just prints the analysis, so the C DSP can be checked against the Python.
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "kaunbola/core.h"

#ifdef __QNX__
#include <devctl.h>
#include <fcntl.h>
#include <unistd.h>
#endif

static double now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1e3 + ts.tv_nsec / 1e6;
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        fprintf(stderr, "usage: %s mics.wav [ref.wav]\n", argv[0]);
        return 2;
    }
    float *mics = NULL, *ref = NULL;
    uint32_t n, rn = 0, rate, rrate;
    uint16_t ch, rch;
    if (kb_wav_read(argv[1], &mics, &n, &ch, &rate) || ch != KB_NMICS || rate != KB_FS) {
        fprintf(stderr, "%s: need a 4-channel 16 kHz 16-bit WAV\n", argv[1]);
        return 1;
    }
    if (argc == 3) {
        if (kb_wav_read(argv[2], &ref, &rn, &rch, &rrate) || rch != 1 || rrate != KB_FS) {
            fprintf(stderr, "%s: need a mono 16 kHz 16-bit WAV\n", argv[2]);
            return 1;
        }
        if (rn < n) {                      /* pad short reference with silence */
            ref = realloc(ref, n * sizeof(float));
            memset(ref + rn, 0, (n - rn) * sizeof(float));
        }
    }

    double t0 = now_ms();
    struct kb_loc loc;
    struct kb_echo ech;
    if (kb_localise(mics, n, &loc)) { fprintf(stderr, "localise failed\n"); return 1; }
    kb_echo_check(mics, n, ref, &ech);
    double t1 = now_ms();

    printf("origin=%s best=%s ratio=%.2f energy_margin_db=%.1f echo=%s coherence=%.2f lag_ms=%.1f dsp_ms=%.1f\n",
           kb_origin_name(loc.origin), kb_hyp_name(loc.best), loc.ratio, loc.energy_margin_db,
           kb_echo_name(ech.verdict), ech.coherence, ech.lag_ms, t1 - t0);

#ifdef __QNX__
    int fd = open(VA_PATH, O_RDWR);
    if (fd < 0) { perror(VA_PATH); return 1; }
    struct va_assert a = { .origin = loc.origin, .echo = ech.verdict,
                           .srp_ratio = (float)loc.ratio, .coherence = (float)ech.coherence };
    int r = devctl(fd, VA_DCMD_ASSERT_ORIGIN, &a, sizeof a, NULL);
    if (r != EOK) { fprintf(stderr, "assert_origin refused: %s\n", strerror(r)); return 1; }
    printf("utt_id=%016llx\n", (unsigned long long)a.utt_id);
    close(fd);
#endif
    free(mics);
    free(ref);
    return 0;
}
