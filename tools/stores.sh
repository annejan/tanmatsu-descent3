#!/bin/sh
# What the sizes of the stores cost in reads from the card, on the PC:
#   tools/stores.sh <level> <plan> <tex> <models> <lightmaps> <sounds>   sizes in kB
# Prints page-ins and the memory in use at the end of the run.
cd "$(dirname "$0")/.." || exit 1
d=run/st-$1-$3-$4-$5-$6; mkdir -p "$d"
sed "s/-loadlevel [0-9]*/-loadlevel $1 -texstore $3 -modelstore $4 -lmstore $5 -soundstore $6/; s/^D3SCOUT_PLAN=.*/D3SCOUT_PLAN=$2/; s/^D3_STEP_MS=.*/D3_STEP_MS=${STEP:-16}/; \$ a D3_KEEP_FREE=-1" run/g8/d3run.txt > "$d/d3run.txt"
host/run.sh "$d" > /dev/null || echo failed
awk -v n="$*" '/^P /{on = $2 !~ /loaded|intro|0-wait/ ? on : 0} /^B /{f++; if (f > 91) {t += $6; tb += $8; l += $12; m += $16; s += $20; if ($6 + $12 + $16 + $20) hit++; fr++}}
  END{printf "%s: %d frames, %d with a load; textures %d (%.1f MB) lightmaps %d models %d sounds %d\n", n, fr, hit, t, tb / 1e6, l, m, s}' "$d/frames.txt"
