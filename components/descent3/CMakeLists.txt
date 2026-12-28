# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Descent 3 for the Tanmatsu, in two parts, after tanmatsu-rct.
#
# The app part (port/app) is this ESP-IDF component: the engine's task, the
# log, the loader.
#
# The engine (upstream/ with patches/, and port/plugin) is a static library
# here, which the main project's CMakeLists.txt links after the app, against
# the app's symbols, to build/<device>/d3.plg (plugin/link_plugin.py). The
# app loads that file from the SD card into PSRAM and runs it there. The app
# must keep every function that the engine calls: plugin_externs.rsp lists
# them for the app's link.
set(requires esp_timer esp_app_format esp_mm esp_psram esp_rom esp_driver_dma pthread fatfs badge-bsp
    tpk_sdlog tpk_crashlog tpk_profiler tpk_display tpk_audio tpk_badge_hid)

# ESP-IDF reads this file twice; the first pass must make nothing.
if(CMAKE_BUILD_EARLY_EXPANSION)
    idf_component_register(INCLUDE_DIRS port PRIV_REQUIRES ${requires})
    return()
endif()

# link_plugin.py says the engine's size and stops when it does not fit.
set(D3_PLUGIN_AREA_KB 7424 CACHE STRING "Size of the PSRAM area that holds the engine: code, data and .bss")

option(D3_PLAY "Keys and sound" OFF)
file(GLOB app_srcs CONFIGURE_DEPENDS port/app/*.c)
if(D3_PLAY)
    file(GLOB play_srcs CONFIGURE_DEPENDS port/play/*.c)
    list(APPEND app_srcs ${play_srcs})
endif()
idf_component_register(
    SRCS ${app_srcs}
    INCLUDE_DIRS port
    PRIV_INCLUDE_DIRS plugin port/play
    PRIV_REQUIRES ${requires}
)
target_compile_definitions(${COMPONENT_LIB} PRIVATE D3_PLUGIN_AREA_KB=${D3_PLUGIN_AREA_KB})
if(D3_PLAY)
    if(NOT "${D3_TEST_VOLUME}" STREQUAL "")
        set_source_files_properties(port/play/d3_sound.c PROPERTIES COMPILE_DEFINITIONS D3_TEST_VOLUME=${D3_TEST_VOLUME})
    endif()
    if(D3_KEYS_TEST)
        set_source_files_properties(port/play/d3_keys.c port/play/d3_input.c port/play/d3_refresh.c port/app/d3_app.c
                                    port/plugin/d3_main.cpp
                                    PROPERTIES COMPILE_DEFINITIONS D3_KEYS_TEST=1)
        set_property(SOURCE port/play/d3_sound.c APPEND PROPERTY COMPILE_DEFINITIONS D3_KEYS_TEST=1)
    endif()
    target_compile_definitions(${COMPONENT_LIB} PUBLIC D3_PLAY=1 $<$<BOOL:${D3_RELEASE}>:D3_RELEASE=1>)
endif()
# exit() goes back to the launcher, malloc() gives zeroes (port/app/d3_app.c).
# Only the plugin calls exit(): without --undefined the app would lose __wrap_exit, and the plugin would get the C library's.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=exit" "-Wl,--undefined=__wrap_exit" "-Wl,--wrap=malloc")
if(D3_PLAY AND D3_KEYS_TEST)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=dw_gdma_channel_enable_ctrl")  # port/play/d3_refresh.c
endif()

# ---- The engine ----
set(HERE ${CMAKE_CURRENT_LIST_DIR})
include(${HERE}/engine.cmake)
idf_build_get_property(python PYTHON)

# SDL's headers only: port/plugin/d3_stubs.cpp has the few functions that are called.
set(SDL_INC ${D3_DEPS}/SDL/include)

add_library(d3_engine STATIC EXCLUDE_FROM_ALL ${D3_SOURCES})
# tools/rvstub: headers of sockets and terminals that the compiler has not; nothing of them is called.
target_include_directories(d3_engine PRIVATE ${D3_INCLUDES} ${SDL_INC} ${D3_TOP}/tools/rvstub)
target_compile_definitions(d3_engine PRIVATE ${D3_DEFINES} _GNU_SOURCE)
set(D3_OPT -O2 CACHE STRING "Optimisation of the engine")
# int32_t is "long" on this compiler; the engine expects "int".
target_compile_options(d3_engine PRIVATE -w ${D3_OPT} ${D3_OPTIONS}
    "SHELL:-U__UINT32_TYPE__ \"-D__UINT32_TYPE__=unsigned int\" -U__INT32_TYPE__ -D__INT32_TYPE__=int"
    "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include ${HERE}/port/plugin/d3_prefix.h>")

add_library(d3_plugin_head OBJECT EXCLUDE_FROM_ALL plugin/plugin_head.c)
target_include_directories(d3_plugin_head PRIVATE plugin)

get_filename_component(tool_dir ${CMAKE_C_COMPILER} DIRECTORY)
set(externs ${CMAKE_CURRENT_BINARY_DIR}/plugin_externs.rsp)
add_custom_command(OUTPUT ${externs}
    COMMAND ${python} ${HERE}/plugin/plugin_externs.py --nm ${tool_dir}/riscv32-esp-elf-nm --out ${externs}
        $<TARGET_FILE:d3_engine>
    DEPENDS ${HERE}/plugin/plugin_externs.py d3_engine
    COMMENT "Listing what the engine uses from the app"
    VERBATIM)
add_custom_target(d3_plugin_externs DEPENDS ${externs})

# For the main project's CMakeLists.txt
set_property(GLOBAL PROPERTY D3_PLUGIN_EXTERNS ${externs})
set_property(GLOBAL PROPERTY D3_PLUGIN_DIR ${HERE}/plugin)
if(D3_PLAY)
    list(TRANSFORM D3_LEVEL_SCRIPTS PREPEND "--overlay=" OUTPUT_VARIABLE overlays)
    set_property(GLOBAL PROPERTY D3_PLUGIN_OVERLAYS ${overlays} --overlay-kb=96)
endif()
