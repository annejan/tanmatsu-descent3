#!/bin/sh
# Builds the PC program of the badge's engine (build-host/d3host), on two cores.
# With the argument "double": build-host-double, without the single precision of the badge (engine.cmake).
# "check": build-host-check, which tests the shortcuts of the engine against the full work.
cd "$(dirname "$0")/.." || exit 1
b=build-host; o=OFF c=OFF
[ "$1" = double ] && b=build-host-double o=ON
[ "$1" = check ] && b=build-host-check c=ON
[ -f $b/build.ninja ] || cmake -G Ninja -S host -B $b -DD3_DOUBLE=$o -DD3_CHECK=$c > /dev/null || exit 1
taskset -c 4,5 nice ninja -C $b -j2 -k0 > $b/log.txt 2>&1
code=$?
grep -E "error:|undefined reference|multiple definition" $b/log.txt | sort | uniq -c | sort -rn | head -60
exit $code
