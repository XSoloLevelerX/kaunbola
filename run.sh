#!/usr/bin/env bash
# Run on the Linux host that runs the QEMU VM.
#   QNX_TARGET=root@<ip> ./run.sh            gate: wavprobe prints channels=4 inside QNX
#   QNX_TARGET=root@<ip> ./run.sh demo       full KaunBola demo on the target
# Get the IP with `mkqnximage --getip` in the VM's runtime folder.
set -euo pipefail
: "${QNX_TARGET:?set QNX_TARGET=root@<ip from mkqnximage --getip>}"
PORT="${QNX_PORT:-22}"
OPTS=(-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null)
make qnx
[ -f demo/driver_open_boot_mics.wav ] || { echo "missing demo WAVs: copy demo/ from the Mac or run 'make demo'"; exit 1; }

if [ "${1:-gate}" = demo ]; then
  ssh -p "$PORT" "${OPTS[@]}" "$QNX_TARGET" "mkdir -p /tmp/kaunbola"
  scp -P "$PORT" "${OPTS[@]}" build/qnx/* run_demo.sh demo/*.wav "$QNX_TARGET:/tmp/kaunbola/"
  ssh -p "$PORT" "${OPTS[@]}" "$QNX_TARGET" "sh /tmp/kaunbola/run_demo.sh"
else
  WAV="${1:-demo/driver_open_boot_mics.wav}"
  [ "$WAV" = gate ] && WAV=demo/driver_open_boot_mics.wav
  scp -P "$PORT" "${OPTS[@]}" build/qnx/wavprobe "$WAV" "$QNX_TARGET:/tmp/"
  ssh -p "$PORT" "${OPTS[@]}" "$QNX_TARGET" "chmod +x /tmp/wavprobe && uname -a && /tmp/wavprobe /tmp/$(basename "$WAV")"
fi
