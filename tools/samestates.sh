#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
# tools/samestates.sh <frames.txt> <frames.txt>: are the game's states (D3SCOUT_HASH) of two runs the same, line by line?
grep '^S' "$1" > "${TMPDIR:-/tmp}/s1.$$"; grep '^S' "$2" > "${TMPDIR:-/tmp}/s2.$$"
wc -l < "${TMPDIR:-/tmp}/s1.$$"; wc -l < "${TMPDIR:-/tmp}/s2.$$"
paste "${TMPDIR:-/tmp}/s1.$$" "${TMPDIR:-/tmp}/s2.$$" | awk 'NF==8{n++; if ($2==$6&&$3==$7&&$4==$8) e++; else if (f=="") f="line " NR ": " $0} END {print n+0, "states in both,", e+0, "equal; first other:", f}'
rm "${TMPDIR:-/tmp}/s1.$$" "${TMPDIR:-/tmp}/s2.$$"
