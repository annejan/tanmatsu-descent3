#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
"""The loudest sample in each half second of a play test's speaker.raw (45000 stereo frames a second)."""
import array
import sys

a = array.array("h")
a.frombytes(open(sys.argv[1], "rb").read())
step = 45000
print(" ".join(str(max(map(abs, a[i:i + step]))) for i in range(0, len(a), step)))
