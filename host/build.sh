#!/bin/sh
# Builds the PC program of the badge's engine (build-host/d3host), on two cores.
# With the argument "double": build-host-double, without the single precision of the badge (engine.cmake).
# "asan": build-host-asan, which finds reads of memory that is gone.
# "play": build-host-play, the game for a person, with host/play_shim.cpp for the badge.
# "play-asan": the same with the address sanitizer, build-host-play-asan.
# "check": build-host-check, which tests the shortcuts of the engine against the full work.
cd "$(dirname "$0")/.." || exit 1
b=build-host; o=OFF c=OFF a=OFF p=OFF
[ "$1" = double ] && b=build-host-double o=ON
[ "$1" = check ] && b=build-host-check c=ON
[ "$1" = asan ] && b=build-host-asan a=ON
[ "$1" = play ] && b=build-host-play p=ON
[ "$1" = play-asan ] && b=build-host-play-asan p=ON a=ON
[ -f $b/build.ninja ] || cmake -G Ninja -S host -B $b -DD3_DOUBLE=$o -DD3_CHECK=$c -DD3_ASAN=$a -DD3_PLAY=$p > /dev/null || exit 1
taskset -c 4,5 nice ninja -C $b -j2 -k0 > $b/log.txt 2>&1
code=$?
grep -E "error:|undefined reference|multiple definition" $b/log.txt | sort | uniq -c | sort -rn | head -60
exit $code
