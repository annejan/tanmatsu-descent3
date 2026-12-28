#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Do the settings live through a start? Plays host/keys/settings-change.txt, which changes some on each page of the options,
# starts again and compares the pages and the settings file. Needs a pilot file: tools/settings.sh <pilot.plt> [<d3host>]
cd "$(dirname "$0")/.." || exit 1
pilot=$1 host=${2:-build-host-play/d3host}
d=$PWD/run/settings
rm -rf "$d"
mkdir -p "$d/keytest/user/savegame" "$d/tmp" "$d/user" "$d/first"
cp "$pilot" "$d/keytest/user/one.plt"
echo "-additionaldir $PWD/gamedata" > "$d/d3play.txt"
play() {
    cp "host/keys/settings-$1.txt" "$d/keytest/keys.txt"
    timeout 170 taskset -c "${CORE:-4}" "$host" "$d" > "$d/$1.txt" 2>&1 || echo "$1: code $?"
    grep "NEVER CAME" "$d/keytest/result.txt"
}
play change
mv "$d"/keytest/*.565 "$d/first/"
cp "$d/keytest/user/.Descent3Registry" "$d/first/registry"
play look
bad=0
# The left part of each page: the lit button at the right pulses
python3 - "$d" << 'X' || bad=1
import glob, sys
def rows(name):
    data = open(name, "rb").read()
    head, pixels = data.split(b"\n", 1)  # a PPM file, 640 x 480
    return [pixels[y * 1920 : y * 1920 + 425 * 3] for y in range(480)]
pages = sorted(glob.glob(sys.argv[1] + "/keytest/look-*.565"))
other = [p for p in pages if rows(p) != rows(p.replace("/keytest/", "/first/"))]
print(len(pages), "pages,", len(other), "differ", *[p.split("/")[-1] for p in other])
sys.exit(len(pages) != 5 or bool(other))
X
without_version() { grep -v '^"M\(aj\|in\)or"\|^"Build"' "$1"; } # the version comes at the second start
without_version "$d/first/registry" > "$d/registry-1"
without_version "$d/keytest/user/.Descent3Registry" > "$d/registry-2"
diff "$d/registry-1" "$d/registry-2" || bad=1
[ $bad = 0 ] && echo "the settings are the same after a new start" || echo "SETTINGS DIFFER"
exit $bad
