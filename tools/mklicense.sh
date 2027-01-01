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
The driver of the BMI270 sensor, in badge-bsp (Bosch Sensortec
GmbH, Nicolai Electronics)                                        BSD-3-Clause, its notice is below
picolibc                                                          BSD-3-Clause and others like it
The compiler's libraries                                          GPL-3.0-or-later WITH GCC-exception-3.1

No file of the game is in the app.

The notice of the BMI270 driver:

   Copyright (c) 2025 Nicolai Electronics
   Copyright (c) 2023 Bosch Sensortec GmbH. All rights reserved.

   BSD-3-Clause

   Redistribution and use in source and binary forms, with or without
   modification, are permitted provided that the following conditions are met:

   1. Redistributions of source code must retain the above copyright
       notice, this list of conditions and the following disclaimer.

   2. Redistributions in binary form must reproduce the above copyright
       notice, this list of conditions and the following disclaimer in the
       documentation and/or other materials provided with the distribution.

   3. Neither the name of the copyright holder nor the names of its
       contributors may be used to endorse or promote products derived from
       this software without specific prior written permission.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
   "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
   LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS
   FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE
   COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,
   INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
   (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
   SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
   HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT,
   STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING
   IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
   POSSIBILITY OF SUCH DAMAGE.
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
