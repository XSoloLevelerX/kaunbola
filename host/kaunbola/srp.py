"""Utterance-level SRP-PHAT over discrete seat and speaker hypotheses.

Method (council/round3.md): 16 kHz, 512-point FFT, hop 256, Hann window,
300-3800 Hz band. PHAT-weighted cross-power of the 6 mic pairs is summed over
voice-active frames, then scored at every jitter point of every hypothesis.
A label is accepted only if best/second >= 1.25 and, for a seat, the mic
nearest that seat is at least 2 dB louder than the farthest (diagonal) mic.
Anything else is AMBIGUOUS (or OVERLAP when two seats tie), which costs the
driver a button press, never authority.
"""
from dataclasses import dataclass, field

import numpy as np

from . import geometry as g

FS = 16000
NFFT = 512
HOP = 256
BAND = (300.0, 3800.0)
RATIO_MIN = 1.25
ENERGY_MIN_DB = 2.0


@dataclass
class Localisation:
    label: str            # seat name, speaker name, AMBIGUOUS or OVERLAP
    best: str             # best-scoring hypothesis, before the acceptance tests
    ratio: float          # best / second-best (other hypothesis)
    energy_margin_db: float
    scores: dict = field(default_factory=dict)

    @property
    def is_speaker(self):
        return self.label.startswith("SPK_")


def stft(x):
    """x: (n_samples, n_ch) -> (n_frames, n_bins, n_ch) complex."""
    win = np.hanning(NFFT)
    n = 1 + max(0, (x.shape[0] - NFFT) // HOP)
    idx = np.arange(NFFT)[None, :] + HOP * np.arange(n)[:, None]
    frames = x[idx] * win[None, :, None]
    return np.fft.rfft(frames, axis=1)


def vad_mask(X, band, rise_db=6.0):
    """Energy VAD on the speech band: a frame is active if it is at least
    rise_db above the noise floor (20th-percentile frame). PHAT gives every
    frame equal weight, so noise-only frames must be kept out."""
    e = 10 * np.log10(np.mean(np.abs(X[:, band, :]) ** 2, axis=(1, 2)) + 1e-12)
    active = e > np.percentile(e, 20) + rise_db
    return active if active.sum() >= 4 else e >= np.percentile(e, 75)


def localise(mics):
    """mics: (n_samples, 4) float array at 16 kHz."""
    X = stft(mics)
    freqs = np.fft.rfftfreq(NFFT, 1 / FS)
    band = (freqs >= BAND[0]) & (freqs <= BAND[1])
    Xb, w = X[vad_mask(X, band)][:, band, :], 2 * np.pi * freqs[band]

    # Averaged PHAT cross-spectrum per pair: (n_pairs, n_bins)
    G = []
    for i, j in g.MIC_PAIRS:
        c = Xb[:, :, i] * np.conj(Xb[:, :, j])
        G.append(np.mean(c / (np.abs(c) + 1e-12), axis=0))
    G = np.array(G)

    scores = {}
    for name, pts in g.hypotheses().items():
        d = np.linalg.norm(pts[:, None, :] - g.MICS[None, :, :], axis=2)  # (27, 4)
        tau = np.stack([(d[:, i] - d[:, j]) / g.SPEED_OF_SOUND
                        for i, j in g.MIC_PAIRS], axis=1)  # (27, 6)
        steer = np.exp(1j * w[None, None, :] * tau[:, :, None])  # (27, 6, bins)
        srp = np.real(np.sum(G[None] * steer, axis=(1, 2))) / G.size
        scores[name] = float(srp.max())

    ranked = sorted(scores, key=scores.get, reverse=True)
    best, second = ranked[0], ranked[1]
    eps = 1e-6
    ratio = max(scores[best], eps) / max(scores[second], eps)

    energy_db = 10 * np.log10(np.mean(np.abs(Xb) ** 2, axis=(0, 1)) + 1e-12)
    margin = 0.0
    if best in g.SEATS:
        # Nearest vs farthest (diagonal) mic: ~10 dB apart by geometry, so it
        # survives the +/-3 dB mic gain spread the sim adds.
        d = np.linalg.norm(g.MICS - g.SEATS[best], axis=1)
        margin = float(energy_db[np.argmin(d)] - energy_db[np.argmax(d)])

    if ratio < RATIO_MIN:
        both_seats = best in g.SEATS and second in g.SEATS
        label = "OVERLAP" if both_seats else "AMBIGUOUS"
    elif best in g.SEATS and margin < ENERGY_MIN_DB:
        label = "AMBIGUOUS"
    else:
        label = best
    return Localisation(label, best, float(ratio), margin, scores)
