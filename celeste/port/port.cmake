# What the port builds of ccleste (CC_SRC: the patched copy tools/patch_celeste.sh makes) and how: shared by the
# firmware's component (components/celeste) and the PC build (tools/pc/CMakeLists.txt). Upstream's celeste.c only:
# port/platform.c replaces its sdl12main.c.
set(CC_PORT_DIR ${CMAKE_CURRENT_LIST_DIR})
set(CC_SOURCES ${CC_SRC}/celeste.c)
# Upstream's code, upstream's warnings: silenced
set_property(SOURCE ${CC_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -w)
set(CC_PORT_SOURCES ${CC_PORT_DIR}/platform.c ${CC_PORT_DIR}/audio.c ${CC_PORT_DIR}/saves.c ${CC_PORT_DIR}/resume.c)
set(CC_INCLUDE_DIRS ${CC_PORT_DIR} ${CC_SRC})
