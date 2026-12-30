#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
# Does this ESP-IDF's C library still write behind a file's buffer (fwrite() that fills it, then fputc())? On the simulator
# with the checked heap: a line "HEAP WRITE" is the error. tools/rv/putc.sh [<build>]
# Then the same with the port kit's repair in the link (tpk_picolibc_fix), as the app has it: no line may come.
# picolibc's releases up to 1.8.11 have it, and with them the toolchain of ESP-IDF 6.0.2. Its main branch has the repair,
# in fwrite() (issue 1374, pull request 1375, merged 2026-08-22).
cd "$(dirname "$0")/../.." || exit 1
o=run/put; mkdir -p $o
build=${1:-build/tanmatsu-release}
bin=$(ls -d ~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-
cat > $o/putc.cpp <<'C'
#include <cstdio>
#include "d3_host.h"
int d3_engine_main(void) {
  static char b[256];
  FILE *f = fopen("/tmp/rv-putc.bin", "wb");
  for (int i = 0; i < 128; i += 32)
    fwrite(b, 1, 32, f); // full: 128 bytes
  fputc('x', f);
  fclose(f);
  return 0;
}
C
gcc -w -O2 -o $o/rvsim tools/rv/rvsim.c -lm || exit 1
fix=port-kit/components/tpk_picolibc_fix/src/tpk_picolibc_fix.c
"${bin}gcc" @$build/toolchain/cflags -O2 -w -c $fix -o $o/fix.o || exit 1
one() { # name, more for the link
    name=$1; shift
    "${bin}g++" @$build/toolchain/cxxflags -O2 -w -std=gnu++20 -nostartfiles -T tools/rv/engine/bare.ld \
        -Wl,--no-warnings -Wl,--wrap=malloc -DBARE_CHECK -I components/descent3/port tools/rv/engine/bare.cpp $o/putc.cpp "$@" \
        -Wl,--unresolved-symbols=ignore-all -o $o/$name.elf || exit 1
    echo "$name:"; RVSIM_PIE=/dev/null $o/rvsim $o/$name.elf 2>&1 | grep -a 'HEAP\|bad' || echo "  no write outside a block"
}
one without
one with $o/fix.o -Wl,--wrap=__bufio_put -Wl,-u,__wrap___bufio_put
