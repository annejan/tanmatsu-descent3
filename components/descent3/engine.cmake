# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The engine's sources and flags, for the plugin (CMakeLists.txt) and for the
# PC program with the same code (host/CMakeLists.txt).
get_filename_component(D3_HERE ${CMAKE_CURRENT_LIST_DIR} ABSOLUTE)
get_filename_component(D3_TOP ${D3_HERE}/../.. ABSOLUTE)
set(D3_UP ${D3_TOP}/upstream)       # Descent 3 with patches/ applied (tools/getengine.sh)
set(D3_DEPS ${D3_TOP}/build-deps)
if(NOT EXISTS ${D3_UP}/Descent3/GameLoop.cpp)
    message(FATAL_ERROR "upstream/ is missing: run tools/getengine.sh")
endif()

file(GLOB D3_SOURCES CONFIGURE_DEPENDS
    ${D3_UP}/2dlib/*.cpp ${D3_UP}/AudioEncode/*.cpp ${D3_UP}/bitmap/*.cpp ${D3_UP}/cfile/*.cpp ${D3_UP}/libmve/*.cpp
    ${D3_UP}/manage/*.cpp ${D3_UP}/music/*.cpp ${D3_UP}/physics/*.cpp ${D3_UP}/ui/*.cpp
    ${D3_UP}/Descent3/*.cpp ${D3_UP}/renderer/Hardware*.cpp
    ${D3_HERE}/port/plugin/*.cpp)
# Not in upstream's own list, or replaced by port/plugin
list(FILTER D3_SOURCES EXCLUDE REGEX
    "/renderer/HardwareOpenGL|/Descent3/sdlmain|/Descent3/mission_download|/Descent3/(d3launch|editor|TableFile|winmain|ctlconfig_)")
foreach(f ddebug/debug ddebug/error ddebug/lnxdebug ddebug/lnxmono ddio/ddio ddio/file ddio/key ddio/lnxfile
        ddio/lnxforcefeedback ddio/lnxio ddio/lnxkey ddio/lnxkey_sdl ddio/lnxmouse ddio/sdlcontroller ddio/sdljoy
        fix/fix grtext/grfont grtext/grtext grtext/textaux linux/lnxdata linux/registry md5/md5 misc/psglob misc/psrand
        misc/pstring model/newstyle model/polymodel rtperformance/rtperformance sndlib/ddsoundload sndlib/hlsoundlib
        sndlib/mixer sndlib/sdlgeometry sndlib/sdlsound sndlib/sndrender sndlib/soundload sndlib/ssl_lib
        stream_audio/osfarchive stream_audio/streamaudio third_party/stb/stb vecmat/vector)
    list(APPEND D3_SOURCES ${D3_UP}/${f}.cpp)
endforeach()
list(APPEND D3_SOURCES ${D3_UP}/third_party/libacm/decode.c)

# log.h of port/plugin must come before logger/. generated/ has the headers that upstream's CMake writes.
set(D3_INCLUDES ${D3_HERE}/port/plugin ${D3_HERE}/port ${D3_UP} ${D3_HERE}/port/generated)
foreach(d cfile ddebug fix lib linux Descent3 ddio misc sndlib AudioEncode stream_audio bitmap grtext module
        rtperformance model ui physics 2dlib libmve third_party/libacm libacm music unzip netcon/inetfile third_party/stb
        renderer manage vecmat md5 scripts)
    list(APPEND D3_INCLUDES ${D3_UP}/${d})
endforeach()
list(APPEND D3_INCLUDES ${D3_DEPS}/glm ${D3_DEPS}/inc)

set(D3_DEFINES D3_BADGE=1 RELEASE=1 NDEBUG CHECKSUM=2273873070UL LOGGER MOCK_CLOCK POSIX PRIMARY_HOG="d3-tanmatsu.hog"
    _USE_OGL_ACTIVE_TEXTURES __LINUX__)
set(D3_OPTIONS $<$<COMPILE_LANGUAGE:CXX>:-std=gnu++17> -ftrivial-auto-var-init=zero -Wno-multichar)

# The files where a frame's time goes, in single precision: the ESP32-P4 has no double, and sqrt() in double took a
# quarter of level 8. -O3 unrolls the loops over three coordinates. port/plugin/d3_float.h gives the C functions their float forms.
# D3_DOUBLE=ON leaves them as upstream has them, to compare the two (host/compare.sh).
option(D3_DOUBLE "Double precision where upstream has it" OFF)
file(GLOB D3_FLOAT_SOURCES ${D3_UP}/physics/*.cpp ${D3_UP}/Descent3/AI*.cpp)
list(APPEND D3_FLOAT_SOURCES ${D3_UP}/vecmat/vector.cpp ${D3_UP}/fix/fix.cpp ${D3_UP}/model/polymodel.cpp
    ${D3_UP}/model/newstyle.cpp ${D3_UP}/sndlib/hlsoundlib.cpp)
foreach(f object viseffect collide BOA WeaponFire terrain TerrainSearch terrainrender render renderobject aipath aigoal
        aistuff bnode fireball hud huddisplay gauges cockpit lighting smallviews)
    if(EXISTS ${D3_UP}/Descent3/${f}.cpp)
        list(APPEND D3_FLOAT_SOURCES ${D3_UP}/Descent3/${f}.cpp)
    endif()
endforeach()
# D3_CHECK=ON does the full work beside each shortcut and logs "D3_CHECK ... wrong" where they differ
option(D3_CHECK "Check the shortcuts" OFF)
if(D3_CHECK)
    list(APPEND D3_DEFINES D3_CHECK=1)
endif()
# D3_PLAY=ON: the game for a person, with keys, mouse, pad and speaker (port/play). Without it the engine flies by script
# and measures (d3run.txt).
option(D3_PLAY "Keys and sound" OFF)
option(D3_RELEASE "The play build without the settings for tests" OFF)
if(D3_PLAY)
    list(APPEND D3_DEFINES D3_PLAY=1)
    if(D3_RELEASE)
        list(APPEND D3_DEFINES D3_RELEASE=1)
    endif()
    # The scripts of every level that the two missions and the training name (the measuring build has levels 1 and 8, with
    # AIGame, generic and clutter). A small file for each, made here; d3_modules.cpp has the same list.
    set(levels TrainingMission level2 level3 level4 level5 Level6 level7 Level9 level10 level11 Level12 level13 level14
        LEVEL15 LevelS1 levelS2)
    string(TOLOWER "level1;level8;${levels}" D3_LEVEL_SCRIPTS)  # overlays of the plugin (link_plugin.py)
    foreach(f ${levels} aigame2 AIGame3 aigame4 BossCamera)
        string(TOLOWER ${f} m)
        file(CONFIGURE OUTPUT ${CMAKE_BINARY_DIR}/scripts/script_${m}.cpp CONTENT
"#define D3_MODULE m_${m}
#define D3_SCRIPT \"scripts/${f}.cpp\"
#define D3_DALLAS 1
#include \"d3_script.inc\"
")
        list(APPEND D3_SOURCES ${CMAKE_BINARY_DIR}/scripts/script_${m}.cpp)
    endforeach()
endif()
if(NOT D3_DOUBLE)
    list(APPEND D3_DEFINES D3_FLOAT=1)
    set_source_files_properties(${D3_FLOAT_SOURCES} PROPERTIES COMPILE_FLAGS
        "-O3 -fsingle-precision-constant -fno-math-errno -include ${D3_HERE}/port/plugin/d3_float.h")
endif()
set_source_files_properties(${D3_HERE}/port/plugin/d3_raster.cpp PROPERTIES COMPILE_FLAGS "-O3 -fsingle-precision-constant -fno-math-errno")
