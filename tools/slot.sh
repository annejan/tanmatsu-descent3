#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Makes work/slot, all that a badge slot of the engine test copies to /sd/descent3:
#   levels.tgz    the game files that levels 1 and 8 need (the app unpacks it at its first start)
#   d3.plg        the engine of the current build
#   d3run-*.txt   one of them goes to the card as d3run.txt
# Needs build-host/d3host (host/build.sh) and the game's files in gamedata/. Never commit work/.
set -e
cd "$(dirname "$0")/.."
settings() { # level stride step fire
    cat <<X
-additionaldir \$D
-tempdir \$D/tmp -nointro -nonetwork -nomousegrab -windowed -Width 400 -Height 240
-pilot scout -randseed 1999 -mission d3 -loadlevel $1
D3SCOUT_LOG=\$D/frames.txt
D3SCOUT_PLAN=wait:60,tour,exit
D3SCOUT_TOUR=2
D3SCOUT_TOUR_STRIDE=$2
D3SCOUT_FIRE=$4
D3_STEP_MS=$3
X
}
if [ "$1" != "-k" ]; then # -k: keep the levels.tgz that is there
    lists=
    for run in "1 8 16 5" "8 8 16 5" "1 5 50 3" "8 5 50 3" "1 7 100 2" "8 7 100 2"; do
        set -- $run
        d=work/collect/$1-$2
        mkdir -p $d
        { settings $1 $2 $3 $4 | grep -v '^-additional'
          echo "-additionaldir $PWD/gamedata"
          echo "D3_FILES=\$D/files.txt"; } > $d/d3run.txt
        host/run.sh $d > /dev/null
        lists="$lists $d/files.txt"
    done
    for l in 1 8; do # all textures and sounds that the level can ask for, not only what the tour met
        d=work/collect/$l-all
        mkdir -p $d
        { settings $l 1 16 0 | grep -v '^-additional\|PLAN\|TOUR'
          echo "-additionaldir $PWD/gamedata"
          echo "-texstore -1 -soundstore -1"
          echo "D3SCOUT_FRAMES=5"
          echo "D3_FILES=\$D/all.txt"; } > $d/d3run.txt
        host/run.sh $d > /dev/null
        grep -i 'ogf$\|wav$' $d/all.txt > $d/files.txt
        lists="$lists $d/files.txt"
    done
    rm -rf work/card
    python3 tools/cardfolder.py --silent work/card $lists
    mkdir -p work/slot
    tar cf - --format=ustar --owner=0 --group=0 -C work/card $(ls work/card) | gzip -9 > work/slot/levels.tgz
fi
settings 1 8 16 5 > work/slot/d3run-1.txt
settings 8 8 16 5 > work/slot/d3run-8.txt
{ settings 8 8 16 5; echo D3_PROFILE=0-wait-60; } > work/slot/d3run-8-profile.txt
{ settings 8 8 16 5; echo STACK_INTERNAL_KB=100; } > work/slot/d3run-8-stack.txt
# The flight: a step of 60 ms, so that a frame moves as far as in play. The drawing starts after the opening film.
for l in 1 8; do
    from=125; [ $l = 1 ] || from=108
    for draw in 1 4; do
        { settings $l 8 60 5 | sed 's/^D3SCOUT_PLAN=.*/D3SCOUT_PLAN=wait:20,fly:500:60,exit/'
          echo D3_DRAW=$draw; echo D3_DRAW_FROM=$from; } > work/slot/d3run-$l-draw$draw.txt
    done
done
# The renderer on both cores with the panel: 5 for the bar, 7 for one core and two in turns, small: 320x192
for l in 1 8; do
    from=125; [ $l = 1 ] || from=108
    for way in both turns small; do
        draw=5; [ $way != turns ] || draw=7
        { settings $l 8 60 5 | sed 's/^D3SCOUT_PLAN=.*/D3SCOUT_PLAN=wait:20,fly:500:60,exit/'
          echo D3_DRAW=$draw; echo D3_DRAW_FROM=$from; echo D3_SHOW=1; echo D3SCOUT_HASH=10; echo D3_DRAW_PICS=100
          [ $way = turns ] || echo D3_MIX=1 # the sound on core 1; the states must be those of turns
          [ $way != small ] || { echo D3_DRAW_W=320; echo D3_DRAW_H=192; }; } > work/slot/d3run-$l-$way.txt
    done
done
echo 720 > work/slot/autotest.txt
[ ! -f build/tanmatsu/d3.plg ] || cp build/tanmatsu/d3.plg work/slot/
ls -l work/slot
