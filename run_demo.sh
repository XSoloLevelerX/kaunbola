#!/bin/sh
# Run on the QNX target (copied there by ./run.sh demo). No policy needed:
# this uses libsecpol's no-policy fallback, where SECPOL_voiceauth_<perm>_GID
# names the group a client must be in. That is the "uid/gid fallback".
#   origin  runs as gid 2001   (only it may assert_origin)
#   agent   runs as gid 2002   (request_action)
#   button  runs as gid 2003   (confirm)
# With a policy loaded, replace each `on -u` with `on -T <type>_t`.
cd "$(dirname "$0")"
export SECPOL_voiceauth_assert_origin_GID=2001
export SECPOL_voiceauth_request_action_GID=2002
export SECPOL_voiceauth_confirm_GID=2003
export SECPOL_voiceauth_read_stats_GID=0

SPEED=${SPEED:-0}
./vehsim -s "$SPEED" </dev/null & VS=$!
./actuators & AC=$!
./authority -u 2001 & AU=$!
sleep 1

step() { echo; echo "== $*"; }
utt() { on -u 2001:2001 ./origin "$1" "$2" | tee /dev/stderr | sed -n 's/^utt_id=//p'; }

step "Meera (driver) says 'open the boot', song playing"
U=$(utt driver_open_boot_mics.wav driver_open_boot_ref.wav)
M=$U
on -u 2002:2002 ./vactl request "$U" open_boot

step "FM ad says 'open the boot' through the driver-door speaker"
U=$(utt radio_open_boot_mics.wav radio_open_boot_ref.wav)
on -u 2002:2002 ./vactl request "$U" open_boot

step "Kabir (rear left) says 'open the boot'"
U=$(utt kabir_open_boot_mics.wav kabir_open_boot_ref.wav)
on -u 2002:2002 ./vactl request "$U" open_boot

step "Replay: the agent reuses Meera's id"
on -u 2002:2002 ./vactl request "$M" open_boot

step "A compromised agent tries to forge the origin"
on -u 2002:2002 ./vactl forge DRIVER

step "vehsim frozen: authority must fail closed"
U=$(utt driver_open_boot_mics.wav driver_open_boot_ref.wav)
kill -STOP $VS
on -u 2002:2002 ./vactl request "$U" open_boot
kill -CONT $VS

step "Stats"
./vactl stats
kill $VS $AC $AU
