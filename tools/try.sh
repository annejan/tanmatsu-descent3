#!/bin/sh
# Take the next commits of work/ (branch edit) into upstream/ (branch memory-cuts), build and measure each against the
# one before.  Usage: tools/try.sh <ref tag> <tag>=<commit> ...
here=$(cd "$(dirname "$0")/.." && pwd); cd "$here" || exit 1
ref=$1; shift; [ "$ref" = - ] && ref=
for a; do
  tag=${a%%=*}; c=${a#*=}
  git -C upstream merge -q --ff-only "$c" || exit 1
  echo "######## $tag: $(git -C upstream log -1 --format=%s)"
  ./tools/check.sh "$tag" "$ref" || exit 1
  ref=$tag
done
