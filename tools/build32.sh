#!/bin/sh
# 32-bit host build of the scout (i386, SSE maths, so floats behave as on a 32-bit float FPU).
# Usage: tools/build32.sh [configure]   Needs 32-bit libSDL3.so.0 and libz.so.1 in /usr/lib, headers in /usr/include,
# and build-deps/{glm,plog,inc/httplib.h} (glm 1.0.1, plog 1.1.10, cpp-httplib 0.23.1).
here=$(cd "$(dirname "$0")/.." && pwd)
d=$here/build-deps
b=$here/build32
export CCACHE_DIR=$d/ccache CCACHE_MAXSIZE=2G
if [ ! -f "$b/build.ninja" ] || [ "$1" = configure ]; then
  mkdir -p "$d/lib32" "$d/cmake"
  ln -sf /usr/lib/libSDL3.so.0 "$d/lib32/libSDL3.so"
  ln -sf /usr/lib/libz.so.1 "$d/lib32/libz.so"
  cat > "$d/cmake/SDL3Config.cmake" <<C
if(NOT TARGET SDL3::SDL3)
add_library(SDL3::SDL3 SHARED IMPORTED)
set_target_properties(SDL3::SDL3 PROPERTIES IMPORTED_LOCATION $d/lib32/libSDL3.so INTERFACE_INCLUDE_DIRECTORIES /usr/include)
endif()
set(SDL3_FOUND TRUE)
set(SDL3_SDL3_FOUND TRUE)
C
  printf 'set(PACKAGE_VERSION 3.4.22)\nset(PACKAGE_VERSION_COMPATIBLE TRUE)\n' > "$d/cmake/SDL3ConfigVersion.cmake"
  cat > "$d/cmake/plogConfig.cmake" <<C
if(NOT TARGET plog::plog)
add_library(plog::plog INTERFACE IMPORTED)
set_target_properties(plog::plog PROPERTIES INTERFACE_INCLUDE_DIRECTORIES $d/plog/include)
endif()
C
  cat > "$d/cmake/glmConfig.cmake" <<C
if(NOT TARGET glm::glm)
add_library(glm::glm INTERFACE IMPORTED)
set_target_properties(glm::glm PROPERTIES INTERFACE_INCLUDE_DIRECTORIES $d/glm)
endif()
C
  f="-m32 -msse2 -mfpmath=sse -march=x86-64 -mtune=generic -D_FILE_OFFSET_BITS=64 -isystem $d/inc"
  cmake -G Ninja -S "$here/upstream" -B "$b" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DENABLE_LOGGER=ON -DENABLE_MOCK_CLOCK=ON \
    -DUSE_VCPKG=OFF -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
    -DCMAKE_C_FLAGS="$f" -DCMAKE_CXX_FLAGS="$f" -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g1 -ftrivial-auto-var-init=zero -DNDEBUG" -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O2 -g1 -ftrivial-auto-var-init=zero -DNDEBUG" \
    -DCMAKE_EXE_LINKER_FLAGS="-rdynamic" -DCMAKE_PREFIX_PATH="$d/cmake" -DSDL3_DIR="$d/cmake" -Dplog_DIR="$d/cmake" -Dglm_DIR="$d/cmake" \
    -DZLIB_LIBRARY="$d/lib32/libz.so" -DZLIB_INCLUDE_DIR=/usr/include -DCPP_HTTPLIB_HEADER="$d/inc/httplib.h" || exit 1
fi
exec taskset -c "${CPUS:-4,5}" ninja -C "$b" -j2 $NINJAFLAGS ${TARGETS:-Descent3 HogFull}
