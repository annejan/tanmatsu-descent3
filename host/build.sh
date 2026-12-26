#!/bin/sh
# Builds the PC program of the badge's engine (build-host/d3host), on two cores.
cd "$(dirname "$0")/.." || exit 1
[ -f build-host/build.ninja ] || cmake -G Ninja -S host -B build-host > /dev/null || exit 1
taskset -c 4,5 nice ninja -C build-host -j2 -k0 > build-host/log.txt 2>&1
code=$?
grep -E "error:|undefined reference|multiple definition" build-host/log.txt | sort | uniq -c | sort -rn | head -60
exit $code
