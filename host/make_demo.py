"""Generate the demo WAVs and print the verdict for each case.

Meera is parked at a fuel stop on the Bengaluru-Mysuru Expressway (speed 0).
Writes, per case, into demo/:
  <case>_mics.wav  4-channel 16 kHz int16 (M1..M4), what the headliner mics hear
  <case>_ref.wav   mono 16 kHz, what the media process sent to the speakers
and demo/results.json with the verdicts.

Usage: .venv/bin/python host/make_demo.py [--out demo] [--snr 20]
"""
import argparse
import json
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
from kaunbola import analyse, geometry as g, sim  # noqa: E402

SECONDS = 3.0
OFFSET = int(0.5 * sim.FS)


def case_driver(rng):
    """Meera (driver) says it while a song plays quietly on all speakers."""
    voice = sim.speech("open the boot", "Tara", rng)
    song = sim.music(SECONDS, rng) * 10 ** (-18 / 20)
    srcs = [(g.SEATS["DRIVER"], sim.pad(voice, len(song), OFFSET), True)]
    srcs += [(p, song, False) for p in g.SPEAKERS.values()]
    return srcs, song


def case_radio(rng):
    """An FM ad says it through the driver-door speaker. Nobody in the car speaks."""
    voice = sim.speech("open the boot", "Rishi", rng)
    bed = sim.music(SECONDS, rng) * 10 ** (-12 / 20)
    program = bed + sim.pad(voice, len(bed), OFFSET)
    srcs = [(g.SPEAKERS["SPK_FRONT_RIGHT_DOOR"], program, False)]
    return srcs, program


def case_kabir(rng):
    """Kabir in the rear-left seat says it, radio off."""
    voice = sim.speech("open the boot", "Aman", rng)
    srcs = [(g.SEATS["REAR_LEFT"], sim.pad(voice, int(SECONDS * sim.FS), OFFSET), True)]
    return srcs, None


CASES = {
    "driver_open_boot": (case_driver, "ALLOW"),
    "radio_open_boot": (case_radio, "DENY"),
    "kabir_open_boot": (case_kabir, "DENY"),
}


def run_case(name, snr_db, seed):
    build, expected = CASES[name]
    rng = np.random.default_rng(seed)
    srcs, ref = build(rng)
    mics = sim.render(srcs, SECONDS, snr_db=snr_db, rng=rng)
    loc, ech, dec = analyse(mics, ref, "open_boot", speed_kmh=0)
    return mics, ref, {
        "case": name, "expected": expected, "verdict": dec.verdict,
        "reason": dec.reason, "origin": loc.label, "best": loc.best,
        "srp_ratio": round(loc.ratio, 2), "energy_margin_db": round(loc.energy_margin_db, 1),
        "echo": ech.verdict, "coherence": round(ech.coherence, 2), "echo_lag_ms": ech.lag_ms,
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="demo")
    ap.add_argument("--snr", type=float, default=20.0)
    args = ap.parse_args()
    out = Path(args.out)
    out.mkdir(exist_ok=True)
    results, ok = [], True
    for i, name in enumerate(CASES):
        mics, ref, r = run_case(name, args.snr, seed=100 + i)
        sim.write_wav(out / f"{name}_mics.wav", mics)
        sim.write_wav(out / f"{name}_ref.wav",
                      ref if ref is not None else np.zeros(len(mics)))
        results.append(r)
        ok &= r["verdict"] == r["expected"]
        print(f"{name:18s} {r['verdict']:10s} (expected {r['expected']:5s}) "
              f"origin={r['origin']:20s} ratio={r['srp_ratio']:<5} "
              f"echo={r['echo']:10s} coh={r['coherence']:<4}  {r['reason']}")
    (out / "results.json").write_text(json.dumps(results, indent=2))
    print("ALL PASS" if ok else "SOME CASES FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
