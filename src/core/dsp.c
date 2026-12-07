/*
 * C port of host/kaunbola/srp.py and echo.py. Keep the two in step: the
 * Python is the reference, tests/c/test_core.c checks the C against it on the
 * demo WAVs.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "kaunbola/core.h"

#define NFFT 512
#define HOP 256
#define NBINS (NFFT / 2 + 1)
#define NPAIRS 6
#define C_SOUND 343.0
#define RATIO_MIN 1.25
#define ENERGY_MIN_DB 2.0
#define SELF_HEARD_MIN 0.6
#define HUMAN_MAX 0.3

static const double MICS[4][3] = {
    {0.35, 0.40, 1.15}, {0.35, -0.40, 1.15}, {-0.60, 0.40, 1.10}, {-0.60, -0.40, 1.10},
};
static const int PAIRS[NPAIRS][2] = {{0, 1}, {0, 2}, {0, 3}, {1, 2}, {1, 3}, {2, 3}};

/* Hypotheses: 4 seats (index = enum va_origin) then 6 speakers. */
#define NSEATS 4
#define NHYP 10
static const char *HYP_NAME[NHYP] = {
    "DRIVER", "CO_DRIVER", "REAR_RIGHT", "REAR_LEFT",
    "SPK_FRONT_RIGHT_DOOR", "SPK_FRONT_LEFT_DOOR", "SPK_REAR_RIGHT_DOOR",
    "SPK_REAR_LEFT_DOOR", "SPK_DASH_RIGHT", "SPK_DASH_LEFT",
};
static const double HYP_POS[NHYP][3] = {
    {0.15, -0.37, 0.95}, {0.15, 0.37, 0.95}, {-0.75, -0.37, 0.92}, {-0.75, 0.37, 0.92},
    {0.30, -0.68, 0.45}, {0.30, 0.68, 0.45}, {-0.65, -0.68, 0.45},
    {-0.65, 0.68, 0.45}, {0.85, -0.40, 0.80}, {0.85, 0.40, 0.80},
};

const char *kb_hyp_name(int i) { return (i >= 0 && i < NHYP) ? HYP_NAME[i] : "?"; }

static double dist(const double *a, const double *b)
{
    double dx = a[0] - b[0], dy = a[1] - b[1], dz = a[2] - b[2];
    return sqrt(dx * dx + dy * dy + dz * dz);
}

static int cmp_double(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

/* numpy.percentile with linear interpolation. Sorts a copy. */
static double percentile(const double *v, size_t n, double q)
{
    double *s = malloc(n * sizeof *s), r;
    memcpy(s, v, n * sizeof *s);
    qsort(s, n, sizeof *s, cmp_double);
    double pos = q / 100.0 * (double)(n - 1);
    size_t lo = (size_t)floor(pos), hi = lo + 1 < n ? lo + 1 : lo;
    r = s[lo] + (s[hi] - s[lo]) * (pos - (double)lo);
    free(s);
    return r;
}

/* ------------------------------------------------------------- SRP-PHAT */

int kb_localise(const float *mics, uint32_t n, struct kb_loc *out)
{
    if (n < NFFT) return -1;
    size_t nfr = 1 + (n - NFFT) / HOP;
    int b0 = (int)ceil(300.0 * NFFT / KB_FS), b1 = (int)floor(3800.0 * NFFT / KB_FS);
    int nb = b1 - b0 + 1;
    double win[NFFT], re[NFFT], im[NFFT];
    for (int i = 0; i < NFFT; i++) win[i] = 0.5 - 0.5 * cos(2 * M_PI * i / (NFFT - 1)); /* np.hanning */

    /* Band spectra for every frame and mic: X[f][m][b] */
    double *Xr = malloc(nfr * 4 * nb * sizeof(double));
    double *Xi = malloc(nfr * 4 * nb * sizeof(double));
    double *fe = malloc(nfr * sizeof(double));
    if (!Xr || !Xi || !fe) { free(Xr); free(Xi); free(fe); return -1; }
    for (size_t f = 0; f < nfr; f++) {
        double e = 0;
        for (int m = 0; m < 4; m++) {
            for (int i = 0; i < NFFT; i++) { re[i] = mics[(f * HOP + i) * 4 + m] * win[i]; im[i] = 0; }
            kb_fft(re, im, NFFT);
            for (int b = 0; b < nb; b++) {
                size_t k = (f * 4 + m) * nb + b;
                Xr[k] = re[b0 + b]; Xi[k] = im[b0 + b];
                e += re[b0 + b] * re[b0 + b] + im[b0 + b] * im[b0 + b];
            }
        }
        fe[f] = 10 * log10(e / (4.0 * nb) + 1e-12);
    }

    /* VAD: rise_db above the 20th-percentile frame; fallback top quarter. */
    double thr = percentile(fe, nfr, 20) + 6.0;
    size_t nact = 0;
    for (size_t f = 0; f < nfr; f++) nact += fe[f] > thr;
    int fallback = nact < 4;
    double thr75 = fallback ? percentile(fe, nfr, 75) : 0;

    double Gr[NPAIRS][NBINS] = {{0}}, Gi[NPAIRS][NBINS] = {{0}}, en[4] = {0};
    nact = 0;
    for (size_t f = 0; f < nfr; f++) {
        if (fallback ? fe[f] < thr75 : fe[f] <= thr) continue;
        nact++;
        for (int p = 0; p < NPAIRS; p++) {
            for (int b = 0; b < nb; b++) {
                size_t ki = (f * 4 + PAIRS[p][0]) * nb + b, kj = (f * 4 + PAIRS[p][1]) * nb + b;
                double cr = Xr[ki] * Xr[kj] + Xi[ki] * Xi[kj];   /* Xi * conj(Xj) */
                double ci = Xi[ki] * Xr[kj] - Xr[ki] * Xi[kj];
                double mag = sqrt(cr * cr + ci * ci) + 1e-12;
                Gr[p][b] += cr / mag; Gi[p][b] += ci / mag;
            }
        }
        for (int m = 0; m < 4; m++)
            for (int b = 0; b < nb; b++) {
                size_t k = (f * 4 + m) * nb + b;
                en[m] += Xr[k] * Xr[k] + Xi[k] * Xi[k];
            }
    }
    free(Xr); free(Xi); free(fe);
    if (!nact) return -1;

    /* Score each hypothesis: max SRP over its jitter grid. */
    double score[NHYP];
    for (int h = 0; h < NHYP; h++) {
        int ng = h < NSEATS ? 5 : 3;
        double reach = h < NSEATS ? 0.15 : 0.10, best = -1e9;
        for (int a = 0; a < ng; a++)
            for (int bb = 0; bb < ng; bb++)
                for (int c = 0; c < ng; c++) {
                    double step = 2 * reach / (ng - 1);
                    double pt[3] = {HYP_POS[h][0] - reach + a * step,
                                    HYP_POS[h][1] - reach + bb * step,
                                    HYP_POS[h][2] - reach + c * step};
                    double d[4], s = 0;
                    for (int m = 0; m < 4; m++) d[m] = dist(pt, MICS[m]);
                    for (int p = 0; p < NPAIRS; p++) {
                        double tau = (d[PAIRS[p][0]] - d[PAIRS[p][1]]) / C_SOUND;
                        for (int b = 0; b < nb; b++) {
                            double w = 2 * M_PI * (double)(b0 + b) * KB_FS / NFFT * tau;
                            s += Gr[p][b] * cos(w) - Gi[p][b] * sin(w);
                        }
                    }
                    s /= (double)nact * NPAIRS * nb;
                    if (s > best) best = s;
                }
        score[h] = best;
    }

    int best = 0, second = -1;
    for (int h = 1; h < NHYP; h++) if (score[h] > score[best]) best = h;
    for (int h = 0; h < NHYP; h++)
        if (h != best && (second < 0 || score[h] > score[second])) second = h;
    double ratio = fmax(score[best], 1e-6) / fmax(score[second], 1e-6);

    double margin = 0;
    if (best < NSEATS) {
        int near = 0, far = 0;
        for (int m = 1; m < 4; m++) {
            if (dist(HYP_POS[best], MICS[m]) < dist(HYP_POS[best], MICS[near])) near = m;
            if (dist(HYP_POS[best], MICS[m]) > dist(HYP_POS[best], MICS[far])) far = m;
        }
        margin = 10 * log10(en[near] + 1e-12) - 10 * log10(en[far] + 1e-12);
    }

    out->best = best;
    out->ratio = ratio;
    out->energy_margin_db = margin;
    if (ratio < RATIO_MIN)
        out->origin = (best < NSEATS && second < NSEATS) ? VA_O_OVERLAP : VA_O_AMBIGUOUS;
    else if (best < NSEATS && margin < ENERGY_MIN_DB)
        out->origin = VA_O_AMBIGUOUS;
    else
        out->origin = best < NSEATS ? best : VA_O_CABIN_SPK;
    return 0;
}

/* --------------------------------------------------------- self-hearing */

static size_t next_pow2(size_t n) { size_t p = 1; while (p < n) p <<= 1; return p; }

int kb_gcc_phat_lag(const float *sig, size_t stride, const float *ref, size_t n, int max_lag)
{
    size_t N = next_pow2(2 * n);
    double *ar = calloc(N, sizeof(double)), *ai = calloc(N, sizeof(double));
    double *br = calloc(N, sizeof(double)), *bi = calloc(N, sizeof(double));
    if (!ar || !ai || !br || !bi) { free(ar); free(ai); free(br); free(bi); return 0; }
    for (size_t i = 0; i < n; i++) { ar[i] = sig[i * stride]; br[i] = ref[i]; }
    kb_fft(ar, ai, N);
    kb_fft(br, bi, N);
    for (size_t k = 0; k < N; k++) {      /* S = A conj(B) / |.| ; then inverse via conj trick */
        double r = ar[k] * br[k] + ai[k] * bi[k], i = ai[k] * br[k] - ar[k] * bi[k];
        double m = sqrt(r * r + i * i) + 1e-12;
        ar[k] = r / m; ai[k] = -i / m;   /* conj for inverse */
    }
    kb_fft(ar, ai, N);                   /* real part of conj(FFT(conj S)) / N = IFFT(S) */
    int best = 0;
    for (int l = 1; l <= max_lag && (size_t)l < N; l++) if (ar[l] > ar[best]) best = l;
    free(ar); free(ai); free(br); free(bi);
    return best;
}

/* Welch MSC between x and y (scipy defaults: periodic hann, 50% overlap,
 * constant detrend), weighted by x's power spectrum over 300-3400 Hz. */
static double weighted_msc(const float *x, size_t xs, const float *y, size_t n)
{
    double win[NFFT];
    for (int i = 0; i < NFFT; i++) win[i] = 0.5 - 0.5 * cos(2 * M_PI * i / NFFT);
    static double Pxx[NBINS], Pyy[NBINS], Pr[NBINS], Pi[NBINS];
    memset(Pxx, 0, sizeof Pxx); memset(Pyy, 0, sizeof Pyy);
    memset(Pr, 0, sizeof Pr); memset(Pi, 0, sizeof Pi);
    double xr[NFFT], xi[NFFT], yr[NFFT], yi[NFFT];
    for (size_t s = 0; s + NFFT <= n; s += HOP) {
        double mx = 0, my = 0;
        for (int i = 0; i < NFFT; i++) { mx += x[(s + i) * xs]; my += y[s + i]; }
        mx /= NFFT; my /= NFFT;
        for (int i = 0; i < NFFT; i++) {
            xr[i] = (x[(s + i) * xs] - mx) * win[i]; xi[i] = 0;
            yr[i] = (y[s + i] - my) * win[i]; yi[i] = 0;
        }
        kb_fft(xr, xi, NFFT);
        kb_fft(yr, yi, NFFT);
        for (int k = 0; k < NBINS; k++) {
            Pxx[k] += xr[k] * xr[k] + xi[k] * xi[k];
            Pyy[k] += yr[k] * yr[k] + yi[k] * yi[k];
            Pr[k] += xr[k] * yr[k] + xi[k] * yi[k];   /* conj(X) Y */
            Pi[k] += xr[k] * yi[k] - xi[k] * yr[k];
        }
    }
    double num = 0, den = 0;
    for (int k = 0; k < NBINS; k++) {
        double f = (double)k * KB_FS / NFFT;
        if (f < 300.0 || f > 3400.0) continue;
        double c = (Pr[k] * Pr[k] + Pi[k] * Pi[k]) / (Pxx[k] * Pyy[k] + 1e-30);
        num += c * Pxx[k];
        den += Pxx[k];
    }
    return num / (den + 1e-20);
}

static void utterance_span(const float *mics, uint32_t n, size_t *a, size_t *b)
{
    size_t nf = 0;
    for (size_t i = 0; i + HOP < n; i += HOP) nf++;
    double *e = malloc((nf ? nf : 1) * sizeof(double));
    for (size_t f = 0; f < nf; f++) {
        double s = 0;
        for (size_t i = f * HOP; i < (f + 1) * HOP; i++)
            for (int m = 0; m < 4; m++) s += (double)mics[i * 4 + m] * mics[i * 4 + m];
        e[f] = 10 * log10(s / (HOP * 4.0) + 1e-12);
    }
    *a = 0; *b = n;
    if (nf) {
        double thr = percentile(e, nf, 20) + 6.0;
        long first = -1, last = -1, cnt = 0;
        for (size_t f = 0; f < nf; f++)
            if (e[f] > thr) { if (first < 0) first = (long)f; last = (long)f; cnt++; }
        if (cnt >= 4) { *a = (size_t)first * HOP; *b = (size_t)(last + 1) * HOP; }
    }
    free(e);
}

int kb_echo_check(const float *mics, uint32_t n, const float *ref, struct kb_echo *out)
{
    out->verdict = VA_E_HUMAN; out->coherence = 0; out->lag_ms = 0;
    double peak = 0;
    for (uint32_t i = 0; ref && i < n; i++) peak = fmax(peak, fabs(ref[i]));
    if (!ref || peak < 1e-6) return 0;      /* nothing was playing */

    size_t a, b;
    utterance_span(mics, n, &a, &b);
    int max_lag = (int)(0.250 * KB_FS);
    double best_c = 0; int best_lag = 0;
    for (int m = 0; m < 4; m++) {
        int lag = kb_gcc_phat_lag(mics + m, 4, ref, n, max_lag);
        size_t lo = a > (size_t)lag ? a : (size_t)lag;
        if (b <= lo || b - lo < 2 * NFFT) continue;
        double c = weighted_msc(mics + lo * 4 + m, 4, ref + (lo - lag), b - lo);
        if (c > best_c) { best_c = c; best_lag = lag; }
    }
    out->coherence = best_c;
    out->lag_ms = 1000.0 * best_lag / KB_FS;
    out->verdict = best_c >= SELF_HEARD_MIN ? VA_E_SELF_HEARD : best_c <= HUMAN_MAX ? VA_E_HUMAN : VA_E_UNSURE;
    return 0;
}
