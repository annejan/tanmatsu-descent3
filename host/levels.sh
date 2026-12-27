#!/bin/sh
# Starts every level of the campaign in the play build, two at a time, and says whether its script was found:
# host/levels.sh [level...]. Folders run/lev<n>.
cd "$(dirname "$0")/.." || exit 1
one() {
  k=level; case $1 in 5 | 12) k=level2 ;; esac
  SETTINGS="-mission d3 -loadlevel $1" SECONDS_MAX=170 CORE=$2 host/play.sh "run/lev$1" "$k" > "run/lev$1.out" 2>&1
  echo "level $1: exit $?, $(grep -c "Module doesn't exist" "run/lev$1/log.txt") scripts missing, shots $(grep -c 'shots [1-9]' "run/lev$1/log.txt"), $(grep -o 'PSRAM free [0-9]* (lowest [0-9]*' "run/lev$1/log.txt" | tail -1)) $(cut -c1-150 "run/lev$1.out" | tr '\n' ' ')"
}
[ $# = 0 ] && set -- 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17
while [ $# -gt 0 ]; do
  one "$1" 4 &
  [ -n "$2" ] && one "$2" 5
  wait
  shift
  if [ $# -gt 0 ]; then shift; fi
done
