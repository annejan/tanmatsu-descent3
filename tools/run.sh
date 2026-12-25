#!/bin/sh
# Run the scout build of Descent 3 headless on one core.
# Usage: tools/run.sh <name> <frames> [level] [extra game args...]
# The game's temporary directory (it unpacks the script modules there) is run/<name>/tmp, not /tmp.
# Env: MISSION (default d3), WRAP (e.g. "valgrind --tool=callgrind ..."), D3SCOUT_MEASURE=a:b, GL=llvmpipe (needs DISPLAY of an Xvfb)
here=$(cd "$(dirname "$0")/.." && pwd)
name=$1; frames=$2; level=${3:-1}; shift; shift; [ $# -gt 0 ] && shift
mkdir -p "$here/run/home" "$here/run/$name/tmp"
export HOME="$here/run/home" XDG_DATA_HOME="$here/run/home/.local/share"
export SDL_AUDIODRIVER=dummy
export D3SCOUT_LOG="$here/run/$name/frames.txt" D3SCOUT_FRAMES=$frames
if [ "$GL" = llvmpipe ]; then
  export LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=0 SDL_VIDEODRIVER=x11
else
  export D3SCOUT_NULLGL=1 SDL_VIDEODRIVER=dummy
fi
cd "$here/gamedata" || exit 1
exec taskset -c 5 $WRAP "$here/build-host/build/Descent3" -additionaldir "$here/gamedata" \
  -tempdir "$here/run/$name/tmp" -nointro -nonetwork -nomousegrab -windowed -pilot scout -mission "${MISSION:-d3}" -loadlevel "$level" "$@" \
  > "$here/run/$name/stdout.txt" 2>&1
