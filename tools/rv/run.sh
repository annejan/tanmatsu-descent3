#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Instructions and cache misses of the drawing code on the badge's processor, without the badge:
#   tools/rv/run.sh run/q8/frame*.cap        (frames of a PC run with D3_DRAW_CAPTURE=<every>)
# A line "C <way> instructions L1-misses of-them-in-internal-memory L2-misses divisions branches". FN=1: by function.
cd "$(dirname "$0")/../.." || exit 1
bin=$(ls -d ~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-
o=run/rv; mkdir -p $o
[ $o/rvsim -nt tools/rv/rvsim.c ] || gcc -w -O2 -fno-strict-aliasing -o $o/rvsim tools/rv/rvsim.c -lm || exit 1
if [ -z "$NOBUILD" ]; then
march=-march=rv32imafc_zicsr_zifencei_zaamo_zalrsc_xesploop_xespv2p1
"${bin}g++" $march -mabi=ilp32f -std=gnu++17 -g -O3 -w -fsingle-precision-constant -fno-math-errno -fno-exceptions -fno-rtti \
    -fno-threadsafe-statics -ffunction-sections -nostartfiles -Wl,-Ttext-segment=0x10000000 -Wl,--gc-sections -Wl,-e,_start \
    --specs=nosys.specs $DEFS -I tools/rv/stub -I components/descent3/port/plugin -I components/descent3/port -I upstream/lib \
    tools/rv/replay.cpp components/descent3/port/plugin/d3_raster.cpp -o $o/replay.elf || exit 1
"${bin}objdump" -d $o/replay.elf | grep "esp\." > $o/pie.txt
fi
export RVSIM_PIE=$PWD/$o/pie.txt
for f; do
    f=$(realpath "$f"); n=$(basename "$(dirname "$f")")-$(basename "$f" .cap)
    (mkdir -p $o/$n && cd $o/$n && ../rvsim ../replay.elf "$f" > out.txt; grep '^C' out.txt | grep -v skip | sed "s/^/$n /"
     [ -z "$FN" ] || grep '^F' out.txt | sort -k2 -rn | head -12)
done
