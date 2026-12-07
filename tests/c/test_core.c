/* Host tests for the portable C core (policy, utterance table, FFT, GCC-PHAT). */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kaunbola/core.h"

static int verdict(int action, int origin, int echo, int speed)
{
    struct kb_decision d;
    kb_decide(action, origin, echo, speed, &d);
    return d.verdict;
}

int main(void)
{
    /* Policy mirrors host/kaunbola/policy.py */
    assert(verdict(VA_A_OPEN_BOOT, VA_O_DRIVER, VA_E_HUMAN, 0) == VA_V_ALLOW);
    assert(verdict(VA_A_OPEN_BOOT, VA_O_DRIVER, VA_E_SELF_HEARD, 0) == VA_V_DENY);
    assert(verdict(VA_A_OPEN_BOOT, VA_O_CABIN_SPK, VA_E_HUMAN, 0) == VA_V_DENY);
    assert(verdict(VA_A_OPEN_BOOT, VA_O_DRIVER, VA_E_HUMAN, 80) == VA_V_DENY);
    assert(verdict(VA_A_OPEN_BOOT, VA_O_DRIVER, VA_E_HUMAN, -1) == VA_V_DENY_FAULT);
    assert(verdict(VA_A_OPEN_BOOT, VA_O_AMBIGUOUS, VA_E_HUMAN, 0) == VA_V_ASK_BUTTON);
    assert(verdict(VA_A_OPEN_BOOT, VA_O_REAR_LEFT, VA_E_HUMAN, 0) == VA_V_DENY);
    assert(verdict(VA_A_UNLOCK_DOORS, VA_O_DRIVER, VA_E_HUMAN, 0) == VA_V_ASK_BUTTON);
    assert(verdict(VA_A_OPEN_WINDOW, VA_O_REAR_LEFT, VA_E_HUMAN, 10) == VA_V_ALLOW);
    assert(kb_action_from_name("open_boot") == VA_A_OPEN_BOOT && kb_action_from_name("fly") == -1);

    /* Utterance ids: single use, 8 s expiry, confirm window 4 s */
    static struct kb_utt_table t;
    uint64_t s = 1000000000ULL;
    kb_utt_add(&t, 42, VA_O_DRIVER, VA_E_HUMAN, 0);
    assert(kb_utt_take(&t, 42, s) != NULL);
    assert(kb_utt_take(&t, 42, s) == NULL);            /* replay refused */
    kb_utt_add(&t, 43, VA_O_DRIVER, VA_E_HUMAN, 0);
    assert(kb_utt_take(&t, 43, 9 * s) == NULL);        /* expired */
    assert(kb_utt_take(&t, 0, s) == NULL);
    struct kb_utt *u = (kb_utt_add(&t, 44, VA_O_AMBIGUOUS, VA_E_HUMAN, 0), kb_utt_take(&t, 44, s));
    u->pending_action = VA_A_OPEN_BOOT; u->pending_since_ns = s;
    assert(kb_utt_pending(&t, 44, 2 * s) == u);
    assert(kb_utt_pending(&t, 44, 6 * s) == NULL);     /* confirm window passed */
    for (uint64_t i = 100; i < 200; i++) kb_utt_add(&t, i, 0, 0, s);  /* table never overflows */

    /* FFT of a unit impulse is flat */
    double re[8] = {1}, im[8] = {0};
    kb_fft(re, im, 8);
    for (int i = 0; i < 8; i++) assert(fabs(re[i] - 1) < 1e-12 && fabs(im[i]) < 1e-12);

    /* GCC-PHAT finds a 400-sample delay */
    size_t n = 16000;
    float *ref = malloc(n * sizeof *ref), *sig = calloc(n, sizeof *sig);
    srand(1);
    for (size_t i = 0; i < n; i++) ref[i] = (float)rand() / (float)RAND_MAX - 0.5f;
    for (size_t i = 400; i < n; i++) sig[i] = ref[i - 400];
    assert(kb_gcc_phat_lag(sig, 1, ref, n, 4000) == 400);
    free(ref); free(sig);

    puts("test_core: all passed");
    return 0;
}
