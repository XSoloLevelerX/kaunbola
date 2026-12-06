#!/usr/bin/env bash
# Copy wavprobe + a demo WAV to the QNX target and print the channel count
# read inside QNX. Run this on the Linux host that runs the QEMU VM.
#   QNX_TARGET=root@192.168.122.x ./run.sh [wav]
# Get the IP with `mkqnximage --getip` in the VM's runtime folder.
set -euo pipefail
: "${QNX_TARGET:?set QNX_TARGET=root@<ip from mkqnximage --getip>}"
PORT="${QNX_PORT:-22}"
WAV="${1:-demo/driver_open_boot_mics.wav}"
BIN=build/qnx/wavprobe

[ -f "$BIN" ] || make qnx
[ -f "$WAV" ] || { echo "missing $WAV: run 'make demo' on a machine with the python venv"; exit 1; }

OPTS=(-o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null)
scp -P "$PORT" "${OPTS[@]}" "$BIN" "$WAV" "$QNX_TARGET:/tmp/"
ssh -p "$PORT" "${OPTS[@]}" "$QNX_TARGET" \
  "chmod +x /tmp/wavprobe && uname -a && /tmp/wavprobe /tmp/$(basename "$WAV")"
