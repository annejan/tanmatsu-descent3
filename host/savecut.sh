#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
# Cuts a save off at each of its steps and looks what the next start makes of it: host/savecut.sh (about 40 s; needs
# host/build.sh play). The PC program saves once; the cuts are made by hand from its file.
cd "$(dirname "$0")/.." || exit 1
d=run/savecut; mkdir -p $d/tmp $d/user/savegame
s=$d/user/savegame/saveg007
play() { # <plan>
  { echo "-additionaldir $PWD/gamedata"; echo "-pilot badge -mission d3 -loadlevel 1"; echo "D3SCOUT_LOG=\$D/frames.txt"
    echo "D3SCOUT_TOUR=2"; echo "D3_DRAW=0"; echo "D3SCOUT_SAVEFILE=\$D/user/savegame/saveg007"; echo "D3SCOUT_PLAN=$1"; } > $d/d3play.txt
  echo 'until phase exit @150' > $d/keys.txt
  timeout 100 taskset -c "${CORE:-4,5}" build-host-play/d3host $d > $d/log.txt 2>&1 || echo "  the program ended with $?"
}
check() { # <what> <expected file>
  if cmp -s "$s" "$2" && [ ! -e "$s.new" ]; then echo "ok   $1"; else echo "BAD  $1"; bad=1; fi
}
bad=0
rm -f "$s" "$s.new"
play wait:20,save,exit
grep -o 'save-[a-zA-Z]*:' $d/log.txt | head -1
[ -s "$s" ] || { echo "no save"; exit 1; }
[ -e "$s.new" ] && echo "BAD  $s.new is left"
tail -c 8 "$s" | grep -q D3SAVEOK || { echo "BAD  no mark"; bad=1; }
cp "$s" $d/new; head -c 600000 $d/new > $d/part; { cat $d/new; } > $d/old; printf 'older' | dd of=$d/old conv=notrunc 2> /dev/null
cp $d/old "$s"; cp $d/part "$s.new"; play wait:3,exit; check "cut while NAME.new was written: the older save stays" $d/old
cp $d/part "$s"; cp $d/new "$s.new"; play wait:3,exit; check "cut while NAME was written: the new save is ended" $d/new
rm "$s"; cp $d/new "$s.new"; play wait:3,exit; check "cut before NAME was there: the new save is ended" $d/new
rm "$s"; cp $d/part "$s.new"; play wait:3,exit
if [ ! -e "$s" ] && [ ! -e "$s.new" ]; then echo "ok   cut in the first save of all: no save"; else echo "BAD  first save"; bad=1; fi
cp $d/new "$s"; play wait:5,load,wait:20,exit; grep -q 'phase 1-load' $d/log.txt && echo "ok   the save loads" || { echo "BAD  load"; bad=1; }
exit $bad
