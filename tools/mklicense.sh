#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Writes metadata/LICENSE, the licence file that goes into the app store with the app: what is in it under which licence,
# then the full text of each (LICENSES/*.txt). tools/mklicense.sh [-]   (-: to the screen)
set -e
export LC_ALL=C  # the same order of the texts everywhere
cd "$(dirname "$0")/.."
text() {
    cat <<'T'
Descent 3 for the Tanmatsu
==========================

The app and its engine file as a whole: GPL-3.0-or-later. Source: https://github.com/annejan/tanmatsu-descent3

Descent 3 (Parallax Software, Descent Developers), with changes   GPL-3.0-or-later
The port layer                                                    GPL-3.0-or-later, parts GPL-2.0-or-later and CC0-1.0
libacm (Marko Kreen)                                              ISC
stb_image_write (Sean Barrett)                                    MIT OR Unlicense
glm (G-Truc Creation), headers                                    MIT
SDL 3 (Sam Lantinga and others), headers                          Zlib
tanmatsu-port-kit                                                 MIT, BSD-2-Clause, Unlicense OR CC0-1.0
ESP-IDF and its components                                        Apache-2.0
FreeRTOS, badge-bsp, TLSF                                         MIT, BSD-3-Clause
picolibc                                                          BSD-3-Clause and others like it
The compiler's libraries                                          GPL-3.0-or-later WITH GCC-exception-3.1

No file of the game is in the app.
T
    for f in LICENSES/[A-KM-Z]*.txt; do  # not LicenseRef: the pictures are not in the app
        printf '\n================================================================\n%s\n' "$(basename "$f" .txt)"
        printf '================================================================\n\n'
        cat "$f"
    done
}
if [ "$1" = - ]; then
    text
else
    text > metadata/LICENSE
    wc -c metadata/LICENSE
fi
