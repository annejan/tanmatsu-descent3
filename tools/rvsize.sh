#!/bin/sh
# Code size of the RV32 trial objects: per source folder, then a trial link of the game executable.
# Usage: tools/rvsize.sh <outdir of rv32.py>
out=$1
tc=$(ls -d ~/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)
cd "$out/obj" || exit 1
echo "text+rodata bytes of the objects, before the link (no dead code removed), by folder:"
for d in */; do
  objs=$(find "$d" -name '*.o')
  [ -z "$objs" ] && continue
  "$tc/riscv32-esp-elf-size" $objs | awk -v d="$d" 'NR>1 {t+=$1; dd+=$2; b+=$3; n++} END {printf "  %-14s %4d objects  text %8d  data %7d  bss %8d\n", d, n, t, dd, b}'
done
echo "script modules (each is a shared library upstream):"
"$tc/riscv32-esp-elf-size" $(find scripts -name '*.o') | awk 'NR>1 {t+=$1; n++; if ($1>m) m=$1} END {printf "  %d objects, text %d in all, largest %d\n", n, t, m}'
# the executable: everything but script modules, multiplayer game modules, connection modules, tools and tests
exe=$(find . -name '*.o' | grep -v -E '^\./(scripts|netgames|netcon|tools|tests)/' | grep -v -E '/tests/|_tests\.dir|HogMaker')
dallas=$(find scripts -name '*.o' | grep -E 'dallas\.dir' )
"$tc/riscv32-esp-elf-g++" -Os -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -nostartfiles \
  -Wl,--gc-sections,-e,main,--unresolved-symbols=ignore-all,-Map=../trial.map -o ../trial.elf $exe > ../trial-link.log 2>&1
echo "trial link of the executable (--gc-sections, entry main, unresolved symbols ignored, libstdc++ and libc linked):"
"$tc/riscv32-esp-elf-size" ../trial.elf
