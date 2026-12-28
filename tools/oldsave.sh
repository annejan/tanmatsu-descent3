#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Does a save of an older build still load, and does the flight go on? On the PC, from LOAD GAME of the main menu.
# tools/oldsave.sh <pilot.plt> <run folder> <save> [<save> ...]      up to eight, each in its own slot
cd "$(dirname "$0")/.." || exit 1
pilot=$1 name=$2
shift 2
d=$PWD/run/$name
rm -rf "$d"
mkdir -p "$d/keytest/user/savegame" "$d/tmp" "$d/user"
cp "$pilot" "$d/keytest/user/"
printf -- '-additionaldir %s/gamedata\nD3_PICTURE_MS=57\n' "$PWD" > "$d/d3play.txt"
k=$d/keytest/keys.txt n=0
printf 'until the only one @100\nuntil Playing MenuMain @20\nwait 4000\n' > "$k"
for save; do
    cp "$save" "$d/keytest/user/savegame/saveg00$n"
    {
        if [ $n = 0 ]; then printf 'tap 26\nwait 2500\n'; else printf 'tap 1\nwait 1500\ntap e050\ntap e050\ntap 1c\nwait 2500\n'; fi
        i=0
        while [ $i -lt $n ]; do printf 'tap e050\n'; i=$((i + 1)); done
        printf 'pic list%d\nmark\ntap 1c\nuntil stores: models @120\nuntil view 1 @60\nwait 2000\npic loaded%d\nnote loaded %s\n' $n $n "$save"
        printf 'key 11 down\nwait 3000\nkey 11 up\nbar L 1000\npic flown%d\nnote flown\n' $n
    } >> "$k"
    n=$((n + 1))
done
echo power >> "$k"
timeout 170 taskset -c "${CORE:-4}" "${D3HOST:-build-host-play/d3host}" "$d" > "$d/log.txt" 2>&1
echo "code $?"
grep -a "loaded\|flown\|NEVER\|end" "$d/keytest/result.txt"
