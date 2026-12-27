#!/bin/sh
# Single against double precision: the same run in build-host and build-host-double (host/build.sh double), then
# the objects at the end of both.   tools/floatcheck.sh <level> [plan] [frame of the dump]
cd "$(dirname "$0")/.." || exit 1
plan=${2:-wait:60,tour,wait:100,exit}
# "nudge": double again, with every robot moved by 0.0001 at the start. It shows how far a tiny difference grows.
for v in "" -double -nudge; do
  d=run/fc$1$v; b=$v; [ "$v" = -nudge ] && b=-double; mkdir -p "$d"
  sed "s/-loadlevel [0-9]*/-loadlevel $1/; s/^D3SCOUT_PLAN=.*/D3SCOUT_PLAN=$plan/; s/^D3SCOUT_TOUR_STRIDE=.*/D3SCOUT_TOUR_STRIDE=${STRIDE:-8}/; \$ a D3SCOUT_DUMPSTATE=${3:-900}" run/g8/d3run.txt > "$d/d3run.txt"
  echo "D3SCOUT_SAVEFILE=$PWD/$d/scout.sav" >> "$d/d3run.txt"
  [ "$v" = -nudge ] && echo "D3SCOUT_NUDGE=0.0001" >> "$d/d3run.txt"
  BIN=$PWD/build-host$b/d3host host/run.sh "$d" 50 > "$d/end.txt" || echo "level $1$v: $(head -1 "$d/end.txt")"
done
for v in "" -nudge; do python3 tools/floatcheck.py run/fc$1-double run/fc$1$v; done
