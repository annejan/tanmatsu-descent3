#!/bin/sh
# Commit a cut in the working tree of the upstream clone (work/).  Usage: tools/cut.sh "<message>"
here=$(cd "$(dirname "$0")/.." && pwd)
git -C "$here/work" add -A && git -C "$here/work" commit -qm "$1

Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>" && git -C "$here/work" log --oneline | head -1
