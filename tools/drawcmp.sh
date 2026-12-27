#!/bin/sh
# Flight of the slot in level $1 with the renderer settings $2.. (D3_DRAW=6 D3_DRAW_W=320 ...): run/$NAME
cd "$(dirname "$0")/.." || exit 1
l=$1; shift; d=run/$NAME; mkdir -p "$d"; rm -f "$d"/*.ppm
sed "s#^-additionaldir .*#-additionaldir $PWD/work/card#; /^D3_DRAW=/d" work/slot/d3run-$l-draw1.txt > "$d/d3run.txt"
echo "D3_DRAW_PICS=${PICS:-25}" >> "$d/d3run.txt"
for s; do echo "$s" >> "$d/d3run.txt"; done
host/run.sh "$d" | grep "phase 1.*ms a"
grep ' renderer:' "$d/log.txt"
