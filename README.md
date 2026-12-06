# KaunBola (who spoke?)

In a car, a voice command should only be obeyed if the right person said it. KaunBola checks **which seat** a command came from and whether the car is just **hearing its own speakers**, before an action like "open the boot" goes through. On QNX 8.0 the verdict comes from an isolated origin process, and only that process can assert where a voice came from.

> Cabin audio is **simulated** with pyroomacoustics. We do not have a car.

Meera is parked at a fuel stop on the Bengaluru-Mysuru Expressway. Her son Kabir is in the back.

| Who says "open the boot" | Seat found | Self-heard? | Verdict |
|---|---|---|---|
| Meera, driver, song playing quietly | DRIVER | no (coherence 0.1) | ALLOW |
| An FM ad, through the driver-door speaker | DRIVER (fooled) | yes (coherence 0.9) | DENY |
| Kabir, rear left | REAR_LEFT | no | DENY |

## Status

- Done: host DSP (cabin sim, SRP-PHAT seat localisation, self-hearing check, policy mirror), demo WAVs, confusion matrix, `wavprobe` C reader.
- Next: QNX 8.0 target in QEMU, then the `/dev/voiceauth` resource manager and secpol `origin_t`. See `NOTES.md`.

## How it works

1. **Mics.** Four headliner mics, 16 kHz.
2. **Where from.** Utterance-level SRP-PHAT over 10 hypotheses (4 seats, 6 speakers). Accept only if best/second >= 1.25 and the nearest mic is louder than the far one; else AMBIGUOUS. (`host/kaunbola/srp.py`)
3. **Self-heard.** Align what the speakers played with each mic (GCC-PHAT, 0-250 ms), then magnitude-squared coherence over 300-3400 Hz. >= 0.6 is the car hearing itself. (`host/kaunbola/echo.py`)
4. **Decide.** Speaker or self-heard: DENY. Ambiguous: ask for the steering-wheel button. Right seat: ALLOW. (`host/kaunbola/policy.py`, to be ported to the QNX authority in C)

## Run (host)

```bash
uv venv --python 3.12 .venv && uv pip install --python .venv/bin/python numpy scipy pyroomacoustics soundfile pytest
make demo     # demo/*.wav + demo/results.json
make test     # python + C tests
make matrix   # confusion matrix; CLIPS=50 for the full run
```

## Run (QNX 8.0, QEMU x86_64)

Toolchain: QNX SDP 8.0, `qcc -Vgcc_ntox86_64`. Target: QNX SDP 8.0 Quick Start Target Image for QEMU on Ubuntu 24.04 x86_64 with KVM.

```bash
source ~/qnx800/qnxsdp-env.sh
make qnx
QNX_TARGET=root@<ip from mkqnximage --getip> ./run.sh
```

## Layout

```
host/kaunbola/   geometry, sim (pyroomacoustics), srp, echo, policy
host/make_demo.py, host/eval_matrix.py
src/wavprobe/    C: read a 4-channel WAV (host and QNX)
tests/           pytest
results/         matrix.md
```

Licence: Apache-2.0.
