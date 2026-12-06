"""Self-hearing check: is the cabin hearing its own loudspeakers?

The media process knows exactly what it sent to the speakers (the reference).
For the utterance span (voice-active part of the clip) we align the reference
to each mic with GCC-PHAT (search 0-250 ms), then take the Welch
magnitude-squared coherence over 300-3400 Hz, weighted by the MIC's power
spectrum. That number reads as "share of what the mic heard during the
utterance that is explained by what the speakers played":

  >= 0.6  -> SELF_HEARD (deny, whatever the words were)
  <= 0.3  -> HUMAN (a person spoke over whatever was playing)
  between -> UNSURE (ask for the wheel button)

A song playing quietly under the driver's voice therefore scores low, while
an advert saying the command scores high. We keep the highest value over the
4 mics, so an error leans towards deny.
"""
from dataclasses import dataclass

import numpy as np
from scipy.signal import coherence, welch

FS = 16000
NPERSEG = 512
MAX_LAG_S = 0.250
BAND = (300.0, 3400.0)
SELF_HEARD_MIN = 0.6
HUMAN_MAX = 0.3


@dataclass
class EchoResult:
    verdict: str        # SELF_HEARD, HUMAN, UNSURE
    coherence: float
    lag_ms: float


def gcc_phat_lag(sig, ref, max_lag):
    """Delay (samples, >= 0) by which `sig` lags `ref`."""
    n = 1 << int(np.ceil(np.log2(len(sig) + len(ref))))
    S = np.fft.rfft(sig, n) * np.conj(np.fft.rfft(ref, n))
    cc = np.fft.irfft(S / (np.abs(S) + 1e-12), n)
    return int(np.argmax(cc[: max_lag + 1]))


def utterance_span(mics, hop=256, rise_db=6.0):
    """First to last frame that is rise_db above the 20th-percentile energy."""
    e = np.array([np.mean(mics[i: i + hop] ** 2)
                  for i in range(0, len(mics) - hop, hop)])
    e = 10 * np.log10(e + 1e-12)
    idx = np.flatnonzero(e > np.percentile(e, 20) + rise_db)
    if len(idx) < 4:
        return 0, len(mics)
    return idx[0] * hop, (idx[-1] + 1) * hop


def check(mics, ref):
    """mics: (n, 4), ref: (n,) what the media process played."""
    if ref is None or np.max(np.abs(ref)) < 1e-6:
        return EchoResult("HUMAN", 0.0, 0.0)  # nothing was playing
    a, b = utterance_span(mics)
    max_lag = int(MAX_LAG_S * FS)
    best_c, best_lag = 0.0, 0
    for ch in range(mics.shape[1]):
        lag = gcc_phat_lag(mics[:, ch], ref, max_lag)
        lo = max(a, lag)
        seg, r = mics[lo:b, ch], ref[lo - lag: b - lag]
        if len(seg) < 2 * NPERSEG:
            continue
        f, cxy = coherence(seg, r, fs=FS, nperseg=NPERSEG)
        _, pmic = welch(seg, fs=FS, nperseg=NPERSEG)
        band = (f >= BAND[0]) & (f <= BAND[1])
        c = float(np.sum(cxy[band] * pmic[band]) / (np.sum(pmic[band]) + 1e-20))
        if c > best_c:
            best_c, best_lag = c, lag
    if best_c >= SELF_HEARD_MIN:
        v = "SELF_HEARD"
    elif best_c <= HUMAN_MAX:
        v = "HUMAN"
    else:
        v = "UNSURE"
    return EchoResult(v, best_c, 1000.0 * best_lag / FS)
