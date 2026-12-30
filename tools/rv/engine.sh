#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The whole engine on the simulator, from the object files of a badge build: tools/rv/engine.sh <folder with d3run.txt> [build]
# Counts between the phase in D3_PROFILE and the next. The times in frames.txt and the log are the simulator's (rvsim.c, cost[]).
cd "$(dirname "$0")/../.." || exit 1
build=${2:-build/tanmatsu}
bin=$(ls -d ~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-
# The app's repair of picolibc's writer, which saves need
fix=$(find $build -name 'tpk_picolibc_fix.c.obj' | head -1)
[ -n "$fix" ] && fix="$fix -Wl,--wrap=__bufio_put -Wl,-u,__wrap___bufio_put"
o=run/rve; mkdir -p $o "$1/tmp" "$1/user"
gcc -w -O2 -march=native -fno-strict-aliasing -o $o/rvsim tools/rv/rvsim.c -lm || exit 1
"${bin}g++" @$build/toolchain/cxxflags -O2 -w -std=gnu++20 -nostartfiles -T tools/rv/engine/bare.ld -Wl,--gc-sections \
    -Wl,--no-warnings -Wl,--wrap=malloc -I components/descent3/port tools/rv/engine/bare.cpp \
    $(find $build/esp-idf/descent3/CMakeFiles/d3_engine.dir -name '*.obj') $(find $build -name '*zlib*.a' | head -1) $fix \
    -o "$1/engine.elf" > $o/link.txt 2>&1 || { grep -m9 'error\|undefined\|multiple' $o/link.txt; exit 1; }
"${bin}objdump" -d "$1/engine.elf" | grep "esp\." > "$1/pie.txt"
export RVSIM_PART=$("${bin}nm" "$1/engine.elf" | awk '$3 == "_ZL8part_now" {print $1}')
cd "$1" && RVSIM_PIE=pie.txt timeout "${SECONDS_MAX:-500}" taskset -c "${CORE:-4}" "$OLDPWD/$o/rvsim" engine.elf > log.txt 2>&1
echo "code $?"; grep -a -v '^[FQ]' log.txt | tail -"${TAIL:-4}" | cut -c1-300
