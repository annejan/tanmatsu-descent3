#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# On the PC: the longest stretch without a sign of life to the badge's stall detector while the game waits for the player,
# loads and saves. tools/watch.sh <pilot.plt> <run folder> [<keys>] [<d3host>]; D3_WATCH=<ms>: stretches worth a line
cd "$(dirname "$0")/.." || exit 1
d=$PWD/run/$2 host=${4:-build-host-play/d3host}
rm -rf "$d"
mkdir -p "$d/keytest/user/savegame" "$d/tmp" "$d/user"
cp "${3:-host/keys/waits.txt}" "$d/keytest/keys.txt"
cp "$1" "$d/keytest/user/"
# REGISTRY=<file>: settings, for example without music: then a menu reads nothing from the card
[ -n "$REGISTRY" ] && cp "$REGISTRY" "$d/keytest/user/.Descent3Registry"
printf -- '-additionaldir %s/gamedata\nD3_PICTURE_MS=57\n' "$PWD" > "$d/d3play.txt"
D3_WATCH=${D3_WATCH:-1000} timeout "${LIMIT:-600}" taskset -c "${CORE:-4}" "$host" "$d" > "$d/log1.txt" 2>&1
echo "code $?"
cat "$d/keytest/result.txt"
grep -a 'watch: \| note ' "$d/log1.txt"
