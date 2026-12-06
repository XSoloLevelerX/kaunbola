"""Simulated car cabin (pyroomacoustics). Cabin audio is SIMULATED, and we say
so in the demo. A shoebox room is optimistic compared with a real car.

Spec (council/round3.md): ShoeBox 2.0 x 1.45 x 1.2 m, RT60 0.07 s,
max_order 12, head jitter +/-15 cm, mic gain +/-3 dB, road noise at a given SNR.
"""
import shutil
import subprocess
from pathlib import Path

import numpy as np
import pyroomacoustics as pra
import soundfile as sf
from scipy.signal import lfilter

from . import geometry as g

FS = 16000
RT60 = 0.07
MAX_ORDER = 12
CACHE = Path(__file__).resolve().parent.parent / ".cache"


def speech(text, voice=None, rng=None):
    """Speech clip at 16 kHz. Uses macOS `say` when present (cached), else a
    synthetic voiced signal so tests still run on Linux."""
    if shutil.which("say"):
        CACHE.mkdir(exist_ok=True)
        key = f"{voice or 'default'}_{text}".replace(" ", "_")
        path = CACHE / f"{key}.wav"
        if not path.exists():
            cmd = ["say", "-o", str(path), "--file-format=WAVE",
                   "--data-format=LEI16@16000", text]
            if voice:
                cmd[1:1] = ["-v", voice]
            subprocess.run(cmd, check=True, capture_output=True)
        x, fs = sf.read(path, dtype="float64")
        assert fs == FS
        return x / (np.max(np.abs(x)) + 1e-9)
    return synthetic_speech(len(text.split()), rng or np.random.default_rng(0))


def synthetic_speech(n_words, rng):
    """Pulse train through two formant resonators, syllable envelope."""
    out = []
    for _ in range(n_words):
        n = int(FS * rng.uniform(0.25, 0.4))
        f0 = rng.uniform(100, 220)
        pulses = np.zeros(n)
        pulses[:: int(FS / f0)] = 1.0
        y = pulses + 0.05 * rng.standard_normal(n)
        for fc, bw in ((rng.uniform(500, 900), 120), (rng.uniform(1200, 2400), 200)):
            r = np.exp(-np.pi * bw / FS)
            y = lfilter([1 - r], [1, -2 * r * np.cos(2 * np.pi * fc / FS), r * r], y)
        out += [y * np.hanning(n), np.zeros(int(0.06 * FS))]
    x = np.concatenate(out)
    return x / np.max(np.abs(x))


def music(seconds, rng):
    """Stand-in for an FM song: chord tones with a beat and a little noise."""
    t = np.arange(int(seconds * FS)) / FS
    x = np.zeros_like(t)
    for root in rng.choice([110, 131, 147, 165, 196], size=3, replace=False):
        for h in (1, 2, 3, 4):
            x += np.sin(2 * np.pi * root * h * t + rng.uniform(0, 6.28)) / h
    beat = 0.6 + 0.4 * (np.sin(2 * np.pi * 2.0 * t) > 0)
    x = x * beat + 0.2 * rng.standard_normal(len(t))
    return x / np.max(np.abs(x))


def pad(x, n, offset=0):
    y = np.zeros(n)
    y[offset: offset + len(x)] = x[: n - offset]
    return y


def render(sources, seconds, snr_db=20.0, rng=None, head_jitter=0.15,
           mic_gain_db=3.0):
    """Render 4-mic audio.

    sources: list of (position_in_car_frame, signal, is_human). Human sources
    get +/- head_jitter on each axis. SNR is measured against the loudest
    source at the mics. Returns (n_samples, 4) float array.
    """
    rng = rng or np.random.default_rng()
    n = int(seconds * FS)
    absorption, _ = pra.inverse_sabine(RT60, g.ROOM_DIM)
    room = pra.ShoeBox(g.ROOM_DIM, fs=FS, materials=pra.Material(absorption),
                       max_order=MAX_ORDER)
    for pos, sig, human in sources:
        p = np.array(pos, dtype=float)
        if human and head_jitter:
            p = p + rng.uniform(-head_jitter, head_jitter, 3)
        p = np.clip(p, [-0.95, -0.67, 0.05], [0.95, 0.67, 1.15])
        room.add_source(g.to_room(p), signal=pad(sig, n))
    room.add_microphone_array(pra.MicrophoneArray(g.to_room(g.MICS).T, FS))
    room.simulate()
    clean = room.mic_array.signals[:, :n].T  # (n, 4)

    if mic_gain_db:
        clean = clean * 10 ** (rng.uniform(-mic_gain_db, mic_gain_db, 4) / 20)
    if snr_db is not None:
        clean = clean + road_noise(n, rng) * noise_scale(clean, snr_db)
    return clean / (np.max(np.abs(clean)) + 1e-9) * 0.9


def road_noise(n, rng):
    """Low-frequency heavy noise, partly shared between mics (diffuse-ish)."""
    shared = lfilter([1.0], [1.0, -0.97], rng.standard_normal(n))
    own = lfilter([1.0], [1.0, -0.97], rng.standard_normal((n, 4)), axis=0)
    x = 0.5 * shared[:, None] + own
    return x / np.std(x)


def noise_scale(clean, snr_db):
    active = np.abs(clean).max(axis=1) > 0.05 * np.abs(clean).max()
    p_sig = np.mean(clean[active] ** 2) if active.any() else np.mean(clean ** 2)
    return np.sqrt(p_sig / 10 ** (snr_db / 10))


def write_wav(path, x):
    sf.write(path, np.clip(x, -1, 1), FS, subtype="PCM_16")
