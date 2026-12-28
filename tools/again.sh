#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# On the PC: a test of port/play/d3_keys.c with more than one start (its step "again"), as the badge does it by itself.
# tools/again.sh <folder with keys.txt, keys2.txt, ...> <pilot.plt> <run folder> [<d3host>]
cd "$(dirname "$0")/.." || exit 1
d=$PWD/run/$3 host=${4:-build-host-play/d3host}
rm -rf "$d"
mkdir -p "$d/keytest/user/savegame" "$d/tmp" "$d/user"
cp "$1"/keys*.txt "$d/keytest/"
cp "$2" "$d/keytest/user/"
printf -- '-additionaldir %s/gamedata\nD3_PICTURE_MS=57\n' "$PWD" > "$d/d3play.txt"
n=1
while :; do
    timeout "${LIMIT:-600}" taskset -c "${CORE:-4}" "$host" "$d" > "$d/log$n.txt" 2>&1
    echo "start $n: code $?"
    [ -f "$d/keytest/next.txt" ] || break
    n=$((n + 1))
done
cat "$d/keytest/result.txt"
