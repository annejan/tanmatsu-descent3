#!/bin/sh
# The captured frames of run/q1 and run/q8 in the simulator, and what they would take on the badge
cd "$(dirname "$0")/../.." || exit 1
DEFS="$DEFS" tools/rv/run.sh run/q8/frame0.cap > /dev/null || exit 1
(taskset -c 4 env NOBUILD=1 tools/rv/run.sh run/q8/*.cap > run/rv/s8.txt & taskset -c 5 env NOBUILD=1 tools/rv/run.sh run/q1/*.cap > run/rv/s1.txt; wait)
python3 tools/rv/price.py
