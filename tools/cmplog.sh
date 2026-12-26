#!/bin/sh
# Kinds of ERROR and WARN lines that one run has more often than another.  Equal pictures do not show a sound that was
# refused or a script module that did not load.   Usage: tools/cmplog.sh <run a> <run b>
here=$(cd "$(dirname "$0")/.." && pwd); t=$(mktemp -d)
k() { grep -E " (ERROR|WARN) " "$here/run/$1/stdout.txt" | sed -E 's/^.*\[[0-9]+\] \[([^@]*)@[0-9]*\]/\1/; s/ in \/.*//; s/\/home[^ ]*//g; s/[-0-9.]+/N/g; s/ - .*//; s/ N .*//' | sort | uniq -c | awk '{n=$1;$1="";print substr($0,2) "\t" n}' | LC_ALL=C sort; }
k "$1" > "$t/a"; k "$2" > "$t/b"
LC_ALL=C join -t "$(printf '\t')" -a 1 -a 2 -e 0 -o 0,1.2,2.2 "$t/a" "$t/b" | awk -F'\t' '$2!=$3{printf "%7d %7d  %s\n",$2,$3,substr($1,1,150)}'
rm -r "$t"
