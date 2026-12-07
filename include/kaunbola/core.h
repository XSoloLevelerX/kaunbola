/*
 * Portable core: no QNX calls, so it builds and is tested on the host.
 * C port of host/kaunbola (srp.py, echo.py, policy.py).
 */
#ifndef KAUNBOLA_CORE_H
#define KAUNBOLA_CORE_H

#include <stddef.h>
#include <stdint.h>

#include "kaunbola/voiceauth.h"

#define KB_FS 16000
#define KB_NMICS 4

/* ---- wav.c ---- */
/* Reads 16-bit PCM. *out is n_frames * channels floats in [-1, 1), interleaved.
 * Returns 0 on success. Caller frees *out. */
int kb_wav_read(const char *path, float **out, uint32_t *frames, uint16_t *channels, uint32_t *rate);

/* ---- fft.c ---- */
void kb_fft(double *re, double *im, size_t n);   /* in place, n a power of 2 */

/* ---- dsp.c ---- */
struct kb_loc {
    int origin;             /* enum va_origin (CABIN_SPK for any speaker) */
    int best;               /* hypothesis index, see kb_hyp_name() */
    double ratio;
    double energy_margin_db;
};
struct kb_echo {
    int verdict;            /* enum va_echo */
    double coherence;
    double lag_ms;
};
const char *kb_hyp_name(int idx);
int kb_localise(const float *mics, uint32_t n, struct kb_loc *out);            /* mics: n x 4 interleaved */
int kb_echo_check(const float *mics, uint32_t n, const float *ref, struct kb_echo *out); /* ref may be NULL */
int kb_gcc_phat_lag(const float *sig, size_t sig_stride, const float *ref, size_t n, int max_lag);

/* ---- policy.c ---- */
struct kb_decision { int verdict; char reason[64]; };
void kb_decide(int action, int origin, int echo, int speed_kmh, struct kb_decision *d);
const char *kb_origin_name(int o);
const char *kb_echo_name(int e);
const char *kb_action_name(int a);
const char *kb_verdict_name(int v);
int kb_action_from_name(const char *s);

/* ---- utt.c: single-use utterance ids with expiry ---- */
#define KB_UTT_SLOTS 32
#define KB_UTT_TTL_NS (8ULL * 1000000000ULL)
#define KB_CONFIRM_WINDOW_NS (4ULL * 1000000000ULL)
struct kb_utt {
    uint64_t id, created_ns, pending_since_ns;
    int origin, echo, used, pending_action, pending_arg;
};
struct kb_utt_table { struct kb_utt slot[KB_UTT_SLOTS]; };
uint64_t kb_utt_add(struct kb_utt_table *t, uint64_t id, int origin, int echo, uint64_t now_ns);
/* Look up an unused, unexpired id and mark it used. NULL if missing/used/expired. */
struct kb_utt *kb_utt_take(struct kb_utt_table *t, uint64_t id, uint64_t now_ns);
/* Pending ASK_BUTTON request; returns NULL if none or confirm window passed. */
struct kb_utt *kb_utt_pending(struct kb_utt_table *t, uint64_t id, uint64_t now_ns);

#endif
