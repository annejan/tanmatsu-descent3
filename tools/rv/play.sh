#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The play build's engine on the simulator as a plugin, with the levels' scripts as overlays: link_plugin.py, the file's
# format and the change of scripts, without the badge. CHECK=1: with a heap that reports every access outside a block. tools/rv/play.sh <folder with d3play.txt> [build]
cd "$(dirname "$0")/../.." || exit 1
build=${2:-build/tanmatsu-play}
bin=$(ls -d ~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-
# The app's repair of picolibc's writer, which saves need
fix=$(find $build -name 'tpk_picolibc_fix.c.obj' | head -1)
[ -n "$fix" ] && fix="$fix -Wl,--wrap=__bufio_put -Wl,-u,__wrap___bufio_put"
o=run/rve; mkdir -p $o "$1/tmp" "$1/user/savegame"
gcc -w -O2 -march=native -fno-strict-aliasing -o $o/rvsim$$ tools/rv/rvsim.c -lm && mv $o/rvsim$$ $o/rvsim || exit 1
kb=$(sed -n 's/.*D3_PLUGIN_AREA_KB=\([0-9]*\).*/\1/p' Makefile | tail -1)
"${bin}g++" @$build/toolchain/cxxflags -O2 -w -std=gnu++20 -nostartfiles -T tools/rv/engine/bare.ld -Wl,--gc-sections \
    -Wl,--no-warnings -Wl,--wrap=malloc -DBARE_PLUGIN="$kb" ${CHECK:+-DBARE_CHECK} -I components/descent3/port -I components/descent3/plugin \
    -Wl,@$build/esp-idf/descent3/plugin_externs.rsp tools/rv/engine/bare.cpp \
    -Wl,-u,d3_host_overlay $(find $build -name '*zlib*.a' | head -1) $fix -o "$1/engine.elf" > $o/link.txt 2>&1 ||
    { grep -m9 'error\|undefined\|multiple' $o/link.txt; exit 1; }
over=$(grep -o 'ov_[a-z0-9]* ' $build/d3.plg.ld | sort -u | sed 's/ov_\(.*\) /--overlay=\1/' | tr '\n' ' ')
python3 components/descent3/plugin/link_plugin.py --name d3 --app "$1/engine.elf" --lib $build/esp-idf/descent3/libd3_engine.a \
    --head "$(find $build -name 'plugin_head.c.obj')" --lds components/descent3/plugin/plugin.ld --out "$1/d3play.plg" \
    --cc "${bin}gcc" --nm "${bin}nm" --objcopy "${bin}objcopy" $over --overlay-kb=96 || exit 1
"${bin}objdump" -d "$1/d3play.plg.elf" | grep "esp\." > "$1/pie.txt"
cd "$1" && RVSIM_PIE=pie.txt timeout "${SECONDS_MAX:-500}" taskset -c "${CORE:-4}" "$OLDPWD/$o/rvsim" engine.elf > log.txt 2>&1
echo "code $?"; grep -a -v '^[FQ]' log.txt | tail -"${TAIL:-4}" | cut -c1-300
