# What the port builds of Wolf4SDL (WL_SRC: the patched copy tools/patch_wolf3d.sh makes) and how: shared by the
# firmware's component (components/wolf3d) and the PC build (tools/pc/CMakeLists.txt). Upstream's sources but
# src/opl3/ (Nuked OPL3: port/opl3.c puts its interface on dbopl), and the optional effects it leaves out by default.
set(WL_PORT_DIR ${CMAKE_CURRENT_LIST_DIR})
set(WL_SOURCES datadir id_ca id_in id_pm id_sd id_us_1 id_vh id_vl layouts_gen signon states wl_act1 wl_act2
    wl_agent wl_debug wl_draw wl_game wl_inter wl_main wl_menu wl_play wl_state wl_text)
list(TRANSFORM WL_SOURCES PREPEND ${WL_SRC}/src/)
list(TRANSFORM WL_SOURCES APPEND .cpp)
# DOSBox's OPL emulator, prboom-go's: its directory in the retro-go tree (the firmware's: wolf3d/ is in it), or
# WL_OPL_DIR (the PC build's)
if(NOT WL_OPL_DIR)
    set(WL_OPL_DIR ${CMAKE_CURRENT_LIST_DIR}/../../prboom-go/components/prboom)
endif()
# Upstream's code, upstream's warnings: silenced
set_property(SOURCE ${WL_SOURCES} ${WL_OPL_DIR}/dbopl.c APPEND PROPERTY COMPILE_OPTIONS -w)
set(WL_PORT_SOURCES ${WL_PORT_DIR}/sdl.c ${WL_PORT_DIR}/input.c ${WL_PORT_DIR}/opl3.c ${WL_PORT_DIR}/saves.c
    ${WL_PORT_DIR}/resume.cpp ${WL_OPL_DIR}/dbopl.c)
# port/ first: its SDL3/ and opl3.h stand in for SDL3's and Nuked's
set(WL_INCLUDE_DIRS ${WL_PORT_DIR} ${WL_SRC}/src ${WL_OPL_DIR})
# Upstream's CMakeLists' defaults, but DEBUGKEYS (Tab cheats: no keyboard here)
set(WL_DEFINITIONS PROJECT_NAME="Intenseflow" PROJECT_VERSION="2026.12.14" PROJECT_STRING="Intenseflow 2026.12.14"
    PROJECT_LOWERNAME="intenseflow" ARTSEXTERN DEMOSEXTERN PLAYDEMOLIKEORIGINAL)
