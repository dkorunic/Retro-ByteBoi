# What the port builds of OpenTyrian (OT_SRC: the patched copy tools/patch_opentyrian.sh makes) and how: shared by
# the firmware's component (components/opentyrian) and the PC build (tools/pc/CMakeLists.txt). Left out: video.c and
# the scalers (port/video.c replaces them: no window, the frame goes to port.h as it is) and network.c's SDL_net
# (built without WITH_NETWORK it's stubs: kept). port/SDL.h stands in for SDL2.
set(OT_PORT_DIR ${CMAKE_CURRENT_LIST_DIR})
file(GLOB OT_SOURCES ${OT_SRC}/src/*.c)
list(REMOVE_ITEM OT_SOURCES ${OT_SRC}/src/video.c ${OT_SRC}/src/video_scale.c ${OT_SRC}/src/video_scale_hqNx.c)
# Upstream's code, upstream's warnings: silenced
set_property(SOURCE ${OT_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -w)
# main() is the platform's: OpenTyrian's is called with the arguments it builds
set_property(SOURCE ${OT_SRC}/src/opentyr.c APPEND PROPERTY COMPILE_DEFINITIONS main=opentyrian_main)
set(OT_PORT_SOURCES ${OT_PORT_DIR}/sdl.c ${OT_PORT_DIR}/input.c ${OT_PORT_DIR}/video.c ${OT_PORT_DIR}/saves.c ${OT_PORT_DIR}/resume.c)
set(OT_INCLUDE_DIRS ${OT_PORT_DIR} ${OT_SRC}/src)
