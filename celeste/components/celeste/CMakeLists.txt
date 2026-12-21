# ccleste (the patched tree tools/patch_retro_go.sh puts in ../../upstream) and port/, as port.cmake lists them
set(CC_SRC ${CMAKE_CURRENT_LIST_DIR}/../../upstream)
include(${CMAKE_CURRENT_LIST_DIR}/../../port/port.cmake)
idf_component_register(SRCS ${CC_SOURCES} ${CC_PORT_SOURCES} INCLUDE_DIRS ${CC_INCLUDE_DIRS} LDFRAGMENTS linker.lf)
# -O2 as retro-go builds its other games (the rest of the image is -Os); rg_setup_compile_options adds the PSRAM
# cache workaround
rg_setup_compile_options(-O2)
