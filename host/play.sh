#!/bin/sh
# Plays the PC program of the play build: host/play.sh <folder> <keys> [<keys>...]. The files of host/keys/ named come one
# after the other (host/play_shim.cpp says what is in them); start.txt makes a new pilot and flies into level 1.
# The folder gets the log, the sound as speaker.raw, and the pictures. SECONDS_MAX, BIN and CORE change the run.
here=$(cd "$(dirname "$0")/.." && pwd)
dir=$1
shift
mkdir -p "$dir/tmp" "$dir/user"
rm -f "$dir/user/badge.plt"
{ echo "-additionaldir $here/gamedata"; echo D3_SHIP=1; [ -n "$SETTINGS" ] && echo "$SETTINGS"; } > "$dir/d3play.txt"
for k in "$@"; do cat "$here/host/keys/$k.txt"; done > "$dir/keys.txt"
timeout "${SECONDS_MAX:-120}" taskset -c "${CORE:-4,5}" "${BIN:-$here/build-host-play/d3host}" "$dir" > "$dir/log.txt" 2>&1
code=$?
for p in "$dir"/*.ppm; do [ -f "$p" ] && magick "$p" "${p%.ppm}.png" && rm "$p"; done
grep -E "NEVER CAME|NOT UNDERSTOOD|exception|ERROR|is lost" "$dir/log.txt"
exit $code
