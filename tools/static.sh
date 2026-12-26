#!/bin/sh
# Static data (.data + .bss) of the 32-bit build without the scout's own: bytes.
here=$(cd "$(dirname "$0")/.." && pwd); b=$here/build32
t=$(size "${1:-$b/build/Descent3}" | awk 'NR==2{print $2+$3}')
s=$(size $b/renderer/CMakeFiles/renderer.dir/scout*.o $b/Descent3/CMakeFiles/Descent3.dir/scout_tour.cpp.o | awk 'NR>1{n+=$2+$3}END{print n}')
echo $((t - s))
