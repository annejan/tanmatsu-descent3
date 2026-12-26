#!/bin/sh
# Commit a cut in the upstream clone and here (as a patch).  Usage: tools/commit-cut.sh "<message>"
here=$(cd "$(dirname "$0")/.." && pwd); cd "$here" || exit 1
t="Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>"
git -C upstream add -A && git -C upstream commit -qm "$1

$t" || exit 1
rm -rf patches; git -C upstream format-patch -q --no-signature -o "$here/patches" f139fdd
git add -A . && git commit -qm "$1

$t" && git log --oneline | head -1
