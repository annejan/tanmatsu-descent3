# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
cmake_minimum_required(VERSION 3.10)
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/port-kit/components)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(application)

# The engine (components/descent3/CMakeLists.txt): linked after the app,
# against its symbols, to build/<device>/d3.plg. The app keeps what the
# engine uses (plugin_externs.rsp), so it is linked after the engine's
# library is compiled.
idf_build_get_property(exe EXECUTABLE)
idf_build_get_property(python PYTHON)
get_property(externs GLOBAL PROPERTY D3_PLUGIN_EXTERNS)
get_property(plugin_dir GLOBAL PROPERTY D3_PLUGIN_DIR)
add_dependencies(${exe} d3_plugin_externs)
set_property(TARGET ${exe} APPEND PROPERTY LINK_DEPENDS ${externs})
target_link_options(${exe} PRIVATE "-Wl,@${externs}")
get_filename_component(tool_dir ${CMAKE_C_COMPILER} DIRECTORY)
set(out ${CMAKE_BINARY_DIR}/d3.plg)
get_property(overlays GLOBAL PROPERTY D3_PLUGIN_OVERLAYS)  # the levels' scripts of the play build, one in memory at a time
add_custom_command(OUTPUT ${out}
    COMMAND ${python} ${plugin_dir}/link_plugin.py --name d3 --app $<TARGET_FILE:${exe}>
        --lib $<TARGET_FILE:d3_engine> --head $<TARGET_OBJECTS:d3_plugin_head>
        --lds ${plugin_dir}/plugin.ld --out ${out} --cc ${CMAKE_C_COMPILER}
        --nm ${tool_dir}/riscv32-esp-elf-nm --objcopy ${tool_dir}/riscv32-esp-elf-objcopy ${overlays}
    DEPENDS ${exe} d3_engine d3_plugin_head ${plugin_dir}/link_plugin.py ${plugin_dir}/plugin.ld
    COMMENT "Linking the engine plugin"
    VERBATIM)
add_custom_target(d3_plugin ALL DEPENDS ${out})

# The engine's own library: its texts and the names of its scripts. No file of the game is in it.
set(hog ${CMAKE_BINARY_DIR}/d3-tanmatsu.hog)
add_custom_command(OUTPUT ${hog}
    COMMAND ${python} ${CMAKE_CURRENT_LIST_DIR}/tools/mkhog.py ${hog}
    DEPENDS ${CMAKE_CURRENT_LIST_DIR}/tools/mkhog.py ${CMAKE_CURRENT_LIST_DIR}/upstream/scripts/data/fullhog/d3-linux-fullhog.txt
    VERBATIM)
add_custom_target(d3_hog ALL DEPENDS ${hog})
