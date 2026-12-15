# KaunBola NOTES

All times IST. Gate: **Mon 7 Dec, 11 PM**. QNX boots in a VM and a C program inside QNX reads a 4-channel WAV. If not, write "DSP runs on host, QNX does authority only" here and stop audio work in QNX.

## Step status

| # | Step | Status | Notes |
|---|---|---|---|
| 0 | Host DSP: cabin sim, SRP-PHAT, self-hearing check | PASS (Mon 7 Dec, 4:20 AM) | `make demo`: driver ALLOW, radio DENY, Kabir (rear) DENY. `make test`: 7 pass |
| 0b | wavprobe.c reads the 4-ch demo WAV on the host (cc) | PASS | `channels=4 rate=16000 frames=48000` |
| 1 | QNX licence + Software Center + QEMU quick start image | TODO (Amartya) | Steps below |
| 2 | x86 Linux host with KVM (GCP, since the Mac is Apple Silicon) | TODO (Amartya) | Steps below |
| 3 | Boot QNX, SSH in, hello world with qcc | TODO | |
| 4 | `./run.sh` prints `channels=4` from inside QNX | TODO | This is the gate |

## Why GCP and not the Mac

- The QEMU quick start image "runs on Ubuntu 22.04 or 24.04" and its launch line uses KVM and a `virbr0` bridge. Source: [QSTI for QEMU, about](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti_qemu/about.html), [additional specs](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti_qemu/additional_specs.html).
- QNX Software Center 2.0 is not supported on macOS hosts (QSC release notes, via search). The Mac is arm64, so no KVM for x86 either.
- So: an x86 Ubuntu VM on GCP with nested virtualization.

## What Amartya does (in order)

### 1. Licence (about 10 min, then up to 1 hour wait)
1. Sign in or create a myQNX account, then open [qnx.com/getqnx](https://qnx.com/getqnx) and accept the free **non-commercial** QNX SDP 8.0 licence. Hackathon use is non-commercial. [Guess] that this fits; the page says hobby, learning and academic use is covered.
2. Deploy the licence. QNX says it can take **up to 1 hour** to show in your myQNX profile, so do this first.

### 2. GCP VM (about 10 min)
gcloud is not installed on the Mac (checked Mon 7 Dec, 4:55 AM). Install it and log in first:

```bash
brew install --cask google-cloud-sdk && gcloud auth login && gcloud config set project <your-project-id>
```

Then:

```bash
gcloud compute instances create qnx-host --zone=asia-south1-a --machine-type=n2-standard-4 --enable-nested-virtualization --image-family=ubuntu-2404-lts-amd64 --image-project=ubuntu-os-cloud --boot-disk-size=60GB
```

Source for the flag: [GCP nested virtualization](https://docs.cloud.google.com/compute/docs/instances/nested-virtualization/enabling). If it fails with an org-policy error, the "Disable VM nested virtualization" constraint is on for your project. Then SSH in with a desktop forward for the QSC GUI:

```bash
gcloud compute ssh qnx-host --zone=asia-south1-a -- -X
```

On the VM:

```bash
sudo apt update && sudo apt install -y qemu-system-x86 qemu-utils libvirt-daemon-system bridge-utils x11-apps make gcc && sudo usermod -aG kvm,libvirt $USER && ls -l /dev/kvm
```

`/dev/kvm` must exist. If not, nested virtualization is off. Log out and back in so the groups apply. Then allow the bridge QEMU uses, and make sure libvirt's default network (which creates `virbr0`) is up:

```bash
sudo mkdir -p /etc/qemu && echo "allow virbr0" | sudo tee -a /etc/qemu/bridge.conf && sudo virsh net-autostart default && sudo virsh net-start default; ip addr show virbr0
```

(`net-start` says "already active" if it is running; that's fine. `virbr0` must show 192.168.122.1.)

(The QNX page also links it into `/usr/local/etc/qemu`, which matters only if you build QEMU 10 from source. Try the Ubuntu QEMU first. [Guess] that it is new enough; the page recommends QEMU 10.)

### 3. QNX Software Center + SDP + image (about 30 min)
1. Download the QNX Software Center **Linux** installer from your myQNX account and copy it to the VM (`gcloud compute scp <installer> qnx-host:~ --zone=asia-south1-a`).
2. Run it on the VM to install QSC itself. If the installer insists on a GUI, it opens on your Mac through `-X` (install XQuartz on the Mac first: `brew install --cask xquartz`, then log out and in).
3. Install SDP 8.0 and the quick start image. **Either** in the GUI (sign in, install **QNX SDP 8.0** to `~/qnx800`, then **Available** tab, search "quick start", install **QNX SDP 8.0 Quick Start Target Image for QEMU**, `com.qnx.qnx800.quickstart.qemu`), **or** headless with the command-line tool, which avoids slow X forwarding from Mumbai:

```bash
printf -- '-myqnx.user\n<your myQNX email>\n-myqnx.password\n<your password>\n' > ~/qsc.opts && chmod 600 ~/qsc.opts
QSC=$(find ~ -name 'qnxsoftwarecenter_clt*' -type f 2>/dev/null | head -1); echo "$QSC"
"$QSC" @$HOME/qsc.opts -mirror
"$QSC" @$HOME/qsc.opts -destination ~/qnx800 -installBaseline qnx800
"$QSC" @$HOME/qsc.opts -destination ~/qnx800 -installPackage com.qnx.qnx800.quickstart.qemu
rm ~/qsc.opts
```

The options file keeps your password out of the QSC log, which the docs warn stores command-line passwords in cleartext. The page gives the pieces (`-mirror` before remote operations, `-destination` before `-installBaseline`, `-installPackage`, `@options_file`) but no full example. `qnx800` as the baseline ID is inferred from its `-Dbase=qnx800` example [Guess]. If `-installBaseline qnx800` fails, run `"$QSC" @$HOME/qsc.opts -listQuery qnx800` and send me the output. Source: [QSC command line](https://qnx.com/developers/docs/qsc/com.qnx.doc.qsc.user_guide/topic/commandline_qsc.html).
4. Unpack and boot:

```bash
cd ~/qnx800/images/qemu && ./unpack_qemu_image.sh
```

```bash
source ~/qnx800/qnxsdp-env.sh && cd ~/qnx800/images/qemu/qemu && mkqnximage --run
```

The default run uses 8 CPUs and 4 GB RAM. The n2-standard-4 has only 4 vCPUs. KVM usually still boots with more guest CPUs than host CPUs, just slower [Guess]. If it won't start, the raw QEMU line uses `-smp 8`; change it to `-smp 4` in the run script `mkqnximage` writes in the runtime folder (`grep -rn smp ~/qnx800/images/qemu/qemu`) and send me the error. Source for `-smp`/`-m`: [additional specs](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti_qemu/additional_specs.html). The launch uses `sudo` for the bridge, so expect a password prompt (GCP users have passwordless sudo). Login is **root / root** on the console. Get the IP from another terminal in the same folder with `mkqnximage --getip`. Exit with Ctrl+A then x, or `mkqnximage --stop`.

Steps source: [QSTI getting started](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti_qemu/getting_started.html).

### 4. Gate run (5 min)
On the VM, clone the repo and copy the demo WAVs from the Mac (the VM has no `say`, so its own `make demo` would use synthetic speech, which also works):

```bash
gcloud compute scp --recurse demo qnx-host:~/kaunbola/ --zone=asia-south1-a
```

Then on the VM:

```bash
cd ~/kaunbola && source ~/qnx800/qnxsdp-env.sh && make qnx && QNX_TARGET=root@$(cd ~/qnx800/images/qemu/qemu && mkqnximage --getip) ./run.sh
```

PASS means the last lines show `channels=4 rate=16000` printed by QNX (`uname` says QNX). Write the result in the table above.

If SSH as root is refused, check `/etc/ssh/sshd_config` on the target for `PermitRootLogin` [Guess]. None of the three quick start pages mentions SSH (re-checked Mon 7 Dec, 5 AM); only console login root/root is documented. If there is no sshd at all, tell me what `ls /etc/ssh; pidin | grep sshd` prints on the QNX console, and I'll give you a no-SSH route.

**Kill switch:** if step 4 isn't PASS by 11 PM tonight, write here: "DSP runs on host, QNX does authority only." The host DSP above already works, so the plan survives; only the "audio inside QNX" claim drops.

## Host DSP results (simulated cabin, say so openly)

- Demo at 20 dB SNR: driver ALLOW (echo coherence 0.10), radio DENY (localised as DRIVER, caught by echo, coherence 0.90+), Kabir rear-left DENY (wrong seat).
- The radio case shows the council's point in practice: the driver-door speaker is about 0.6 m from Meera's head, and SRP-PHAT labels it DRIVER. Only the self-hearing check stops it. Keep this in the video.
- Matrix, 5 clips per cell, 10 sources x 4 SNRs (`make matrix`): false-driver acceptance 0/180 (Wilson 95% CI 0% to 2.1%); driver accepted at 10 dB 5/5. Too few clips to claim the 1% target; run `make matrix CLIPS=50` on GCP (not this Mac) for the write-up.
- At 0 dB SNR, more clips fall to AMBIGUOUS (wheel button). That's by design: DSP errors cost convenience, never authority.

## Decisions and deviations from council/round3.md

- Self-hearing score is coherence weighted by the **mic** power over the utterance span, not a flat band average. A flat average over the whole clip called the driver SELF_HEARD whenever a song played under her voice. The weighted score reads as "share of what the mic heard that the speakers explain".
- Seat hypotheses use a +/-15 cm, 125-point grid (speakers keep +/-10 cm, 27 points), to match the +/-15 cm head jitter the sim applies.
- Energy cross-check compares the nearest mic with the farthest (diagonal) mic, not with the mean of the others. With +/-3 dB mic gain spread, the mean-based check failed on correct seats.
- Speech comes from macOS `say` (voices Tara, Rishi, Aman). The WAVs are git-ignored and regenerated; on Linux a synthetic voiced signal is used instead.

## Links used
- https://qnx.com/getqnx
- https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti_qemu/getting_started.html
- https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti_qemu/additional_specs.html
- https://docs.cloud.google.com/compute/docs/instances/nested-virtualization/enabling
- https://qnx.com/developers/docs/qsc/com.qnx.doc.qsc.user_guide/topic/commandline_qsc.html (headless QSC, if X forwarding is painful)

## Gate log

- Thu 10 Dec, 5:30 AM IST (progress audit): QNX audio gate (due Mon 7 Dec 11 PM) MISSED, no QNX target yet. Kill switch applied: DSP runs on host, QNX does authority only. Secpol gate (due Wed 9 Dec 6 PM) not tested; per-process uid/GID fallback stands until secpol is tried on first boot.
