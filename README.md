# KaunBola (who spoke?)

In a car, a voice command should only be obeyed if the right person said it. KaunBola checks **which seat** a command came from and whether the car is just **hearing its own speakers**, before an action like "open the boot" goes through. On QNX 8.0, a resource manager decides. Only the origin process may tell it where a voice came from, and the kernel (secpol) vouches for who sent each message.

> Cabin audio is **simulated** with pyroomacoustics. We do not have a car.

Meera is parked at a fuel stop on the Bengaluru-Mysuru Expressway. Her son Kabir is in the back.

| Who says "open the boot" | Seat found | Self-heard? | Verdict |
|---|---|---|---|
| Meera, driver, song playing quietly | DRIVER | no (coherence 0.18) | ALLOW |
| An FM ad, through the driver-door speaker | DRIVER (fooled) | yes (coherence 0.94) | DENY |
| Kabir, rear left | REAR_LEFT | no | DENY |

Localisation alone labels the FM ad as the driver: that speaker is about 0.6 m from Meera's head. Only the self-hearing check stops it.

## Architecture

```
 host (Mac / Linux)                     QNX 8.0 target (QEMU x86_64)
 ------------------                     -------------------------------------------------------------
 cabin_sim (pyroomacoustics)            origin  [origin_t]           reads 4-mic WAV + speaker reference,
   4 headliner mics + speaker ref  ---> src/origin/origin.c          SRP-PHAT seat + coherence (src/core/dsp.c)
   demo/*_mics.wav, *_ref.wav                |
                                             | devctl VA_DCMD_ASSERT_ORIGIN  (only origin_t / its GID may)
                                             v
                                        authority  /dev/voiceauth    resource manager, src/authority/authority.c
 LLM agent (later) ------------------>    - secpol_check_permission() on every devctl
   holds only an utterance id             - random 64-bit utt_id, single use, 8 s expiry (src/core/utt.c)
   vactl request <utt_id> open_boot       - kb_decide(): speaker/self-heard -> DENY (src/core/policy.c)
   [agent_t]                              - TimerTimeout 2 ms -> vehsim, 5 ms -> actuators: timeout = DENY_FAULT
                                             |                        |
 wheel button: vactl confirm <id>            v name_open/MsgSend      v name_open/MsgSend
   [button_t], 4 s window               vehsim [vehsim_t]        actuators [actuator_t]
                                        speed (stdin, -d delay)  boot / doors / windows (prints)
```

Verdicts: **ALLOW**, **ASK_BUTTON** (ambiguous origin or high-risk action: the driver presses the wheel button within 4 s), **DENY**, **DENY_FAULT** (a dependency missed its deadline; we fail closed), **EXPIRED** (unknown, replayed or old utterance id).

## Where QNX is used (for judges)

| QNX feature | File and function |
|---|---|
| Resource manager `/dev/voiceauth`, custom devctls | `src/authority/authority.c`: `main()` (`resmgr_attach`), `io_devctl()`; `include/kaunbola/voiceauth.h` (`__DIOTF` commands) |
| secpol custom class `voiceauth`, types `origin_t` / `agent_t` / `button_t` | `policy/kaunbola.pol`; `authority.c`: `allowed()` calls `secpol_check_permission()` |
| No-policy fallback (per-group) | `run_demo.sh`: `SECPOL_voiceauth_<perm>_GID` + `on -u`; `authority -u` adds a `ConnectClientInfo()` euid check |
| Fail closed on deadlines | `authority.c`: `send_timed()` uses `TimerTimeout()` before `MsgSend()` |
| Message passing between processes | `vehsim.c`, `actuators.c`: `name_attach()` + `MsgReceive()`/`MsgReply()` |

## Status

- Done and tested on the host: cabin sim, SRP-PHAT, self-hearing check, policy (Python reference + C port that matches it on all demo cases), utterance table, `wavprobe`, `origin`. `make test` = C tests + 10 pytest.
- Written, **not yet compiled for QNX** (needs the SDP): `authority`, `vehsim`, `actuators`, `vactl`, `run_demo.sh`, `policy/kaunbola.pol`.
- As of Tue 15 Dec 2026 (hackathon submission): nothing has run on a QNX target. The QNX SDP was not installed in time, so the QNX-side code above is written against QNX 8.0 APIs but uncompiled. Target: none yet; the QNX 8.0 Quick Start image in QEMU x86_64 is planned.
- Next: boot QNX in QEMU (`NOTES.md`), `make qnx`, `./run.sh`, then `./run.sh demo`. Then load the secpol policy.

## Run (host)

```bash
uv venv --python 3.12 .venv && uv pip install --python .venv/bin/python numpy scipy pyroomacoustics soundfile pytest
make demo     # demo/*.wav + demo/results.json
make test     # C tests + pytest (C DSP checked against Python)
make matrix   # confusion matrix; CLIPS=50 for the full run
./build/host/origin demo/radio_open_boot_mics.wav demo/radio_open_boot_ref.wav
```

## Run (QNX 8.0, QEMU x86_64)

Toolchain: QNX SDP 8.0, `qcc -Vgcc_ntox86_64`. Target: QNX SDP 8.0 Quick Start Target Image for QEMU on Ubuntu x86_64 with KVM.

```bash
source ~/qnx800/qnxsdp-env.sh
make qnx
QNX_TARGET=root@<ip from mkqnximage --getip> ./run.sh        # gate: channels=4 read inside QNX
QNX_TARGET=root@<ip> ./run.sh demo                             # full demo, no policy (GID fallback)
```

`run_demo.sh` plays six scenes: driver ALLOW, radio DENY, Kabir DENY, replayed id EXPIRED, forged origin refused (EPERM), and vehsim frozen with `kill -STOP` giving DENY_FAULT.

### secpol (Wed 9 Dec gate)

1. Run the target with `--secpol=open` and use `secpolgenerate` to record a base policy while the demo runs.
2. Merge `policy/kaunbola.pol`, compile with `secpolcompile`, rebuild the image with the policy.
3. In `run_demo.sh`, replace `on -u <gid>` with `on -T origin_t`, `on -T agent_t`, `on -T button_t`.

If that fails by the gate, keep the GID fallback and say so in the submission. [Unverified] exact secpolgenerate/mkqnximage flags; check on the target.

## Layout

```
host/kaunbola/     Python reference: geometry, sim, srp, echo, policy
host/make_demo.py, host/eval_matrix.py
include/kaunbola/  voiceauth.h (protocol), core.h (portable core API)
src/core/          portable C: dsp.c (SRP-PHAT, coherence), fft.c, policy.c, utt.c, wav.c
src/origin/        origin process (host + QNX)
src/authority/     /dev/voiceauth resource manager (QNX)
src/vehsim/, src/actuators/, src/vactl/   (QNX)
src/wavprobe/      day-1 WAV reader (host + QNX)
policy/            secpol fragment
tests/             pytest + tests/c/test_core.c
```

Licence: Apache-2.0.
