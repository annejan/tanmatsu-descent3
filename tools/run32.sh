#!/bin/sh
# One headless run of the 32-bit scout build on one core, for the memory-cuts round.
# Usage: tools/run32.sh <name> <level> <plan> [extra game args...]
#   plan: steps with commas: tour, wait:<frames>, save, load, warp:<level>, exit   (upstream Descent3/scout_tour.cpp)
# Env: STRIDE (every n-th view, default 8), FIRE (fire at every k-th view, default 5), PICS=k (a picture every k-th
# view), DUMP=1 (heap by call stack at every step), PEAKDUMP=<bytes> (once, when the heap passes that), CORE, BIN.
here=$(cd "$(dirname "$0")/.." && pwd)
name=$1; level=$2; plan=$3; shift 3
r=$here/run/$name
rm -rf "$r"; mkdir -p "$r/tmp" "$r/home"
export HOME="$r/home" XDG_DATA_HOME="$r/home/.local/share" SDL_AUDIODRIVER=dummy SDL_VIDEODRIVER=dummy D3SCOUT_NULLGL=1
export D3SCOUT_LOG="$r/frames.txt" D3SCOUT_PLAN="$plan" D3SCOUT_TOUR=2 D3SCOUT_TOUR_STRIDE="${STRIDE:-8}" D3SCOUT_FIRE="${FIRE:-5}"
export D3SCOUT_SAVEFILE="$r/scout.sav" D3SCOUT_PICSTRIDE="${PICS:-0}"
[ -n "$PICS" ] && { mkdir -p "$r/pics"; export D3SCOUT_PICS="$r/pics"; }
[ -n "$DUMP" ] && export D3SCOUT_HEAPDUMP="$r/heap"
[ -n "$PEAKDUMP" ] && export D3SCOUT_HEAPDUMP="$r/heap" D3SCOUT_PEAKDUMP="$PEAKDUMP:$r/heap.peak"
export DBUS_SESSION_BUS_ADDRESS=unix:path=/nonexistent
cd "$here/gamedata" || exit 1
taskset -c "${CORE:-4}" $WRAP "${BIN:-$here/build32/build/Descent3}" -additionaldir "$here/gamedata" -additionaldir "$here/build32/build" \
  -tempdir "$r/tmp" -nointro -nonetwork -nomousegrab -windowed -Width 400 -Height 240 -pilot scout -randseed 1999 -mission "${MISSION:-d3}" \
  -loadlevel "$level" "$@" > "$r/stdout.txt" 2>&1
code=$?
grep '^P ' "$r/frames.txt"
# The game's signal handler leaves with exit code 0
case $plan in *exit) grep -q '^P exit' "$r/frames.txt" || code=99;; esac
# Script modules of another build do not load (checksum); the game goes on without them and does less
grep -q "Unable to load module ([a-zA-Z0-9]" "$r/stdout.txt" && { echo "script modules do not match the program"; code=98; }
[ $code = 0 ] || { echo "exit code $code"; tail -3 "$r/stdout.txt"; }
exit $code
