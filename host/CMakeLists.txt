# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
# The badge's engine as a 32-bit PC program (host/run.sh):
#   cmake -G Ninja -S host -B build-host && ninja -C build-host -j2
cmake_minimum_required(VERSION 3.16)
project(d3host C CXX)
set(D3_ROOT ${CMAKE_CURRENT_LIST_DIR}/..)
include(${D3_ROOT}/components/descent3/engine.cmake)
add_executable(d3host host_main.cpp ${D3_SOURCES})
if(D3_PLAY) # the badge's own input and sound code, on play_shim.cpp
    set(play ${D3_ROOT}/components/descent3/port/play)
    target_sources(d3host PRIVATE play_shim.cpp ${play}/d3_input.c ${play}/d3_sound.c ${play}/d3_keys.c)
    set(kit ${D3_ROOT}/port-kit/components)
    set(managed ${D3_ROOT}/managed_components)
    set(badge_inc ${CMAKE_CURRENT_LIST_DIR}/shim ${play} ${kit}/tpk_audio/include ${kit}/tpk_badge_hid/include
        ${managed}/badgeteam__badge-bsp ${managed}/badgeteam__hid-host/include)
    set_source_files_properties(play_shim.cpp ${play}/d3_input.c ${play}/d3_sound.c ${play}/d3_keys.c PROPERTIES
        INCLUDE_DIRECTORIES "${badge_inc}" COMPILE_FLAGS "-Wall")
    set_source_files_properties(${D3_ROOT}/components/descent3/port/plugin/d3_main.cpp PROPERTIES COMPILE_DEFINITIONS D3_KEYS_TEST=1)
endif()
target_include_directories(d3host PRIVATE ${D3_INCLUDES})
target_compile_definitions(d3host PRIVATE ${D3_DEFINES} _FILE_OFFSET_BITS=64)
set(arch -m32 -msse2 -mfpmath=sse -march=x86-64 -mtune=generic)
target_compile_options(d3host PRIVATE ${arch} -O2 -g1 -w -fno-omit-frame-pointer -no-pie -fno-pie ${D3_OPTIONS} -ffunction-sections -fdata-sections)
if(D3_ASAN) # reads of memory that is gone (host/build.sh asan)
    target_compile_options(d3host PRIVATE -fsanitize=address -fsanitize-recover=address)
    target_link_options(d3host PRIVATE -fsanitize=address -fsanitize-recover=address)
endif()
target_link_options(d3host PRIVATE ${arch} -no-pie -Wl,--gc-sections -Wl,--wrap=malloc)
