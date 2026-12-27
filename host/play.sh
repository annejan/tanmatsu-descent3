#!/bin/sh
# Plays the PC program of the play build with keys.txt (host/play_shim.cpp): host/play.sh <folder> [seconds]
here=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$1/tmp" "$1/user"
timeout "${2:-100}" taskset -c "${CORE:-4,5}" "${BIN:-$here/build-host-play/d3host}" "$1" > "$1/log.txt" 2>&1
code=$?
for p in "$1"/*.ppm; do [ -f "$p" ] && magick "$p" "${p%.ppm}.png"; done
grep -E "NEVER CAME|NOT UNDERSTOOD|exception" "$1/log.txt"
exit $code
