#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Fetches what the build needs beside this repository, each at one commit, and leaves alone what is there:
#   upstream/    Descent 3 of github.com/DescentDevelopers/Descent3 with patches/ on it, a commit for each patch
#   build-deps/  the headers of glm, plog and SDL 3 (of SDL nothing is linked: port/plugin/d3_stubs.cpp)
# tools/getengine.sh
set -e
cd "$(dirname "$0")/.."

get() { # <folder> <repository> <commit> [<path that is enough>]
    [ -d "$1" ] && return
    rm -rf "$1.part"
    git init -q "$1.part"
    git -C "$1.part" remote add origin "https://github.com/$2"
    [ -n "$4" ] && git -C "$1.part" sparse-checkout set "$4"
    git -C "$1.part" fetch -q --depth 1 ${4:+--filter=blob:none} origin "$3"
    git -C "$1.part" -c advice.detachedHead=false checkout -q FETCH_HEAD
    [ "$1" != upstream ] || patch_it "$1.part"
    mv "$1.part" "$1"
    echo "$1: $2 at $3"
}
patch_it() {
    # The same names and dates for everyone, so the same commits
    for p in patches/*.patch; do
        GIT_COMMITTER_NAME=tanmatsu GIT_COMMITTER_EMAIL=tanmatsu@localhost git -C "$1" am -q --committer-date-is-author-date \
            "$PWD/$p" || { echo "$p does not fit" >&2; exit 1; }
    done
}

mkdir -p build-deps
get upstream DescentDevelopers/Descent3 f139fddff5cf50868c882b8e3c2f081419a5bfc7
get build-deps/glm g-truc/glm 0af55ccecd98d4e5a8d1fad7de25ba429d60e863 glm
get build-deps/plog SergiusTheBest/plog e21baecd4753f14da64ede979c5a19302618b752 include
get build-deps/SDL libsdl-org/SDL 4efb4a0d95e8187a77f2574d197e6843e483c5bf include
