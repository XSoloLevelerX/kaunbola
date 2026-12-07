# PROGRESS: QNX Global (KaunBola)

Audited Mon 7 Dec, 5:10 AM IST from files, git log and NOTES.md. Times are IST. Update this file after every work block.
Sessions seen: Cursor/Claude Code sessions in this folder (they write NOTES.md and the folder CLAUDE.md). Root audit by the project thread.

## Done

- Host DSP: cabin sim, SRP-PHAT seat localisation, self-hearing check. Demo: driver ALLOW, radio DENY, Kabir DENY. 7 tests pass (Mon 7 Dec 4:20 AM)
- Matrix eval: false-driver acceptance 0/180 at 4 SNRs
- wavprobe.c reads the 4-channel WAV on the host. LICENSE added. Pushed to private repo XSoloLevelerX/kaunbola
- QNX side written (Mon 7 Dec, 8:30 PM): portable C core (src/core: SRP-PHAT, coherence, policy, single-use utterance ids), C origin matches Python on all 3 demo cases; authority /dev/voiceauth resmgr with secpol_check_permission + TimerTimeout fail-closed; vehsim, actuators, vactl; policy/kaunbola.pol; run_demo.sh (6 scenes, GID fallback); README with architecture diagram and QNX file map. `make test`: C tests + 10 pytest pass

## In progress

- QNX binaries (authority, vehsim, actuators, vactl) are written but NOT compiled: needs the SDP (`make qnx`). Expect small fixes on first compile

## Remaining (to the final submission checklist)

- Gate: QNX boots in a VM and `./run.sh` prints channels=4 from inside QNX. By Mon 7 Dec 11 PM. If not, write 'DSP runs on host, QNX does authority only' in NOTES.md
- Gate: secpol type `origin_t` for /dev/voiceauth works, else per-process uid fallback. By Wed 9 Dec 6 PM
- Demo v0 on target: Tue 8 Dec
- First `make qnx` + `./run.sh demo` on target; fix compile errors (code written, untested on QNX)
- Optional: 10 ms periodic timer in origin with missed-deadline count, tracelogger p99, CPU hog test
- Devpost draft: Fri 11 Dec 9 PM
- Matrix with 50 clips per cell for the write-up (run on the VM, not the Mac)
- Final checklist: public repo + OSS licence (make the repo public before submit), build steps, description citing files and functions, YouTube video under 3 min on target. Submit Tue 15 Dec 8 PM (hard Wed 16 Dec 12:30 AM)

## Needs Amartya

- Accept the free non-commercial QNX SDP 8.0 licence at qnx.com/getqnx (can take 1 h to deploy). By Mon 7 Dec 6 PM
- GCP VM for KVM: ZERO SPEND RULE. n2-standard-4 is not in GCP's always-free tier. Only create it if your GCP account has free-trial credit left; check Billing first. If no credit, tell the session: we take the kill switch (DSP on host, QNX does authority only) or find a free x86 Linux box [Guess] on alternatives
- Install gcloud on the Mac and log in (NOTES.md has the commands)

