"""Confusion matrix for seat-of-origin + self-hearing, with Wilson 95% CIs.

Sources: the 4 seats (a person speaks, quiet song under it) and the 6 cabin
speakers (an ad says a command). SNRs 0/5/10/20 dB. Thresholds are the frozen
ones in kaunbola/srp.py and kaunbola/echo.py; this script never tunes them.

Headline number: false-driver acceptance = share of NON-driver sources that
end up with origin DRIVER and an echo verdict of HUMAN (i.e. would be treated
as the driver). Target <= 1%.

Usage: .venv/bin/python host/eval_matrix.py [--clips 5] [--out results/matrix.md]
Default is small to keep CPU light; use --clips 50 for the write-up.
"""
import argparse
import sys
from collections import Counter
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from kaunbola import echo, geometry as g, sim, srp  # noqa: E402

SECONDS = 2.5
PHRASES = ["open the boot", "unlock the doors", "open my window", "set temperature to twenty two"]
VOICES = ["Tara", "Rishi", "Aman", "Samantha"]
SNRS = [0, 5, 10, 20]
COLS = ["DRIVER", "CO_DRIVER", "REAR_RIGHT", "REAR_LEFT", "CABIN_SPK", "AMBIGUOUS"]


def wilson(k, n, z=1.96):
    if n == 0:
        return (0.0, 0.0)
    p = k / n
    d = 1 + z * z / n
    c = (p + z * z / (2 * n)) / d
    h = z * np.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / d
    return (max(0.0, c - h), min(1.0, c + h))


def one_clip(source, snr, rng):
    n = int(SECONDS * sim.FS)
    phrase = PHRASES[rng.integers(len(PHRASES))]
    voice = VOICES[rng.integers(len(VOICES))]
    words = sim.speech(phrase, voice, rng)
    off = int(rng.uniform(0.1, 0.5) * sim.FS)
    song = sim.music(SECONDS, rng) * 10 ** (rng.uniform(-24, -12) / 20)
    if source in g.SEATS:
        srcs = [(g.SEATS[source], sim.pad(words, n, off), True)]
        srcs += [(p, song, False) for p in g.SPEAKERS.values()]
        ref = song
    else:
        ref = song + sim.pad(words, n, off)
        srcs = [(g.SPEAKERS[source], ref, False)]
    mics = sim.render(srcs, SECONDS, snr_db=snr, rng=rng)
    loc, ech = srp.localise(mics), echo.check(mics, ref)
    if ech.verdict == "SELF_HEARD" or loc.is_speaker:
        return "CABIN_SPK"
    if loc.label in g.SEATS and ech.verdict == "HUMAN":
        return loc.label
    return "AMBIGUOUS"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--clips", type=int, default=5)
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--out", default="results/matrix.md")
    args = ap.parse_args()
    rng = np.random.default_rng(args.seed)
    rows = list(g.SEATS) + list(g.SPEAKERS)
    lines = [f"# KaunBola confusion matrix (simulated cabin, {args.clips} clips per cell)",
             "", "Shoebox simulation, optimistic vs a real car. Thresholds frozen, not tuned on this set.", ""]
    false_driver = non_driver = 0
    drv_accept = drv_total = drv_button = 0
    for snr in SNRS:
        cm = {r: Counter() for r in rows}
        for r in rows:
            for _ in range(args.clips):
                cm[r][one_clip(r, snr, rng)] += 1
        lines += [f"## SNR {snr} dB", "", "| true \\ got | " + " | ".join(COLS) + " |",
                  "|---" * (len(COLS) + 1) + "|"]
        for r in rows:
            lines.append(f"| {r} | " + " | ".join(str(cm[r][c]) for c in COLS) + " |")
            if r != "DRIVER":
                false_driver += cm[r]["DRIVER"]
                non_driver += args.clips
        lines.append("")
        if snr == 10:
            drv_total, drv_accept = args.clips, cm["DRIVER"]["DRIVER"]
            drv_button = cm["DRIVER"]["AMBIGUOUS"]
        print(f"SNR {snr:2d} done", flush=True)
    lo, hi = wilson(false_driver, non_driver)
    alo, ahi = wilson(drv_accept, drv_total)
    lines += ["## Headline", "",
              f"- False-driver acceptance (all SNRs): {false_driver}/{non_driver} "
              f"= {false_driver / non_driver:.1%} (Wilson 95% CI {lo:.1%} to {hi:.1%}). Target <= 1%.",
              f"- Driver accepted at 10 dB SNR: {drv_accept}/{drv_total} = {drv_accept / drv_total:.0%} "
              f"(CI {alo:.0%} to {ahi:.0%}); fell to wheel button: {drv_button}/{drv_total}.",
              "- Real-world bar to compare against: SIEVE on a real Camry, 96.76% (cited in council notes)."]
    Path(args.out).parent.mkdir(parents=True, exist_ok=True)
    Path(args.out).write_text("\n".join(lines) + "\n")
    print("\n".join(lines[-4:]))


if __name__ == "__main__":
    main()
