#!/bin/sh
# Runs the badge's engine on the PC on a card folder: host/run.sh <folder> [seconds]. The folder has d3run.txt.
# BIN: another program than build-host/d3host.
here=$(cd "$(dirname "$0")/.." && pwd)
mkdir -p "$1/tmp" "$1/user"
timeout "${2:-100}" taskset -c "${CORE:-4}" $WRAP "${BIN:-$here/build-host/d3host}" "$1" > "$1/log.txt" 2>&1
code=$?
grep -q "phase exit" "$1/log.txt" || { echo "did not reach the end (code $code)"; tail -5 "$1/log.txt"; exit 1; }
grep "phase" "$1/log.txt"
