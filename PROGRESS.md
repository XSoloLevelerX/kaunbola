# PROGRESS: QNX Global (KaunBola)

**STATUS: submitting as is** (Tue 15 Dec, 10 PM IST). Dropped at 7:03 PM, then revived at 9:44 PM on Amartya's ask to submit everything. Nothing has run on QNX (no SDP installed); the entry says so plainly and shows the host run. Earlier status line: (Tue 15 Dec, 7:03 PM IST, Amartya's choice in the project thread). Not submitted. The QNX SDP, licence and target never arrived, so nothing ran on QNX; host tests still pass (Tue 15 Dec 6:57 PM). Nothing remaining. Kept for the record.

Audited Thu 10 Dec, 5:30 AM IST from git log, files and NOTES.md. Times are IST. Update this file after every work block.
Last commit: Mon 7 Dec 8:06 PM (1a41d3b). No file in this folder has changed since Mon 7 Dec ~8:30 PM.

## Done
- 2026-12-07 8:20 PM IST: myQNX account profile submitted (Academic Student, PEC). Waiting on email confirmation key, then request FREE Non-Commercial License (qnx.com/products/everywhere/).

- Host DSP: cabin sim, SRP-PHAT seat localisation, self-hearing check. Demo: driver ALLOW, radio DENY, Kabir DENY. 7 tests pass (Mon 7 Dec 4:20 AM)
- Matrix eval: false-driver acceptance 0/180 at 4 SNRs
- wavprobe.c reads the 4-channel WAV on the host. LICENSE added. Pushed to private repo XSoloLevelerX/kaunbola
- QNX side written (Mon 7 Dec, 8:30 PM): portable C core (src/core: SRP-PHAT, coherence, policy, single-use utterance ids), C origin matches Python on all 3 demo cases; authority /dev/voiceauth resmgr with secpol_check_permission + TimerTimeout fail-closed; vehsim, actuators, vactl; policy/kaunbola.pol; run_demo.sh (6 scenes, GID fallback); README with architecture diagram and QNX file map. `make test`: C tests + 10 pytest pass

- Fri 11 Dec, 3:20 AM IST (key-free block): DEVPOST.md drafted (all text fields, judge file map, video plan, pre-submit check; placeholders [TARGET] [LAT] [SECPOL] for after the target run). Checked the secpol calls in authority.c against the QNX 8.0 docs (secpol_get_permission / secpol_check_permission prototypes match; with flags 0 it returns a handle even with no policy, so the GID fallback works). Fixed run_demo.sh: the "replay Meera's id" step reused Kabir's id; it now reuses Meera's. Added the missing <errno.h> to vactl.c (EOK). `make test` passes. Deadline re-checked: Tue 15 Dec 2 PM ET = Wed 16 Dec 12:30 AM IST
- Uncommitted for Amartya to review and commit: DEVPOST.md (new), run_demo.sh, src/vactl/vactl.c, this file, CLAUDE.md

## In progress

- QNX binaries (authority, vehsim, actuators, vactl) are written but NOT compiled: needs the SDP (`make qnx`). No QNX licence or target exists yet, so nothing has run on QNX

## Overdue (as of Thu 10 Dec, 5:30 AM)

- **Gate: QNX boots and reads 4-channel audio. Was due Mon 7 Dec 11 PM. MISSED, so the kill switch applies (SUPERIOR rule 9): DSP runs on host, QNX does authority only.** Logged in NOTES.md
- **Gate: secpol `origin_t`. Was due Wed 9 Dec 6 PM. Not tested** (no target). Per the plan, the fallback is per-process uid/GID checks; `run_demo.sh` already has the GID fallback. Try secpol once on first boot; if it fails, keep the fallback and say so in the submission
- QNX licence acceptance. Was due Mon 7 Dec 6 PM
- Demo v0 on target. Was due Tue 8 Dec

## Remaining (to the final submission checklist)

- QNX licence + a free x86 target, then first `make qnx` + `./run.sh demo`; fix compile errors (code untested on QNX). New checkpoint: **QNX target booted by Fri 11 Dec 6 PM**. If not, warn Amartya: submit Tue 15 Dec is at risk because the whole entry depends on code running on QNX
- Optional: 10 ms periodic timer in origin with missed-deadline count, tracelogger p99, CPU hog test
- Devpost draft: done (DEVPOST.md). Fill [TARGET] [LAT] [SECPOL] after the first target run
- Matrix with 50 clips per cell for the write-up (run on the VM, not the Mac)
- Final polish and video: Mon 14 Dec
- Final checklist: public repo + OSS licence (make the repo public before submit), build steps, description citing files and functions, YouTube video under 3 min on target. Submit Tue 15 Dec 8 PM (hard Wed 16 Dec 12:30 AM)

## Needs Amartya

- **By Thu 10 Dec, 12 PM (was Mon 7 Dec 6 PM, OVERDUE):** finish the myQNX email confirmation, then request the free non-commercial QNX SDP 8.0 licence at qnx.com/getqnx (can take 1 h to deploy)
- **By Thu 10 Dec, 12 PM:** say which target to use. GCP VM for KVM: ZERO SPEND RULE. n2-standard-4 is not in GCP's always-free tier. Only create it if your GCP account has free-trial credit left; check Billing first. Otherwise a free x86 Linux box or QEMU on any PC you have [Guess] on alternatives
- Install gcloud on the Mac and log in, only if the GCP route is chosen (NOTES.md has the commands)
