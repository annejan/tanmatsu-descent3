#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
# Does this ESP-IDF's C library still write behind a file's buffer (fwrite() that fills it, then fputc())? On the simulator
# with the checked heap: a line "HEAP WRITE" is the error. tools/rv/putc.sh
# picolibc's releases up to 1.8.11 have it, and with them the toolchain of ESP-IDF 6.0.2. Its main branch has the repair,
# in fwrite() (issue 1374, pull request 1375, merged 2026-08-22).
cd "$(dirname "$0")/../.." || exit 1
o=run/put; mkdir -p $o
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
"${bin}g++" @build/tanmatsu-play/toolchain/cxxflags -O2 -w -std=gnu++20 -nostartfiles -T tools/rv/engine/bare.ld \
    -Wl,--no-warnings -Wl,--wrap=malloc -DBARE_CHECK -I components/descent3/port tools/rv/engine/bare.cpp $o/putc.cpp \
    -Wl,--unresolved-symbols=ignore-all -o $o/putc.elf || exit 1
RVSIM_PIE=/dev/null $o/rvsim $o/putc.elf 2>&1 | grep -a 'HEAP\|bad'
