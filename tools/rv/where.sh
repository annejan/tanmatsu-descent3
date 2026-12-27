#!/bin/sh
# Instructions by function over all frames of the last tools/rv/all.sh, only the new renderer's
cd "$(dirname "$0")/../.." || exit 1
cat run/rv/q*/out.txt | awk '/^F/{s[$4]+=$2;m[$4]+=$3}END{for(k in s)printf "%10d %8d %s\n",s[k]/20,m[k]/20,k}' | sort -rn | grep -v 'L4drawI' | head -${1:-12}
