# Wolf4SDL (the patched tree tools/patch_retro_go.sh puts in ../../upstream) and port/, as port.cmake lists them
set(WL_SRC ${CMAKE_CURRENT_LIST_DIR}/../../upstream)
include(${CMAKE_CURRENT_LIST_DIR}/../../port/port.cmake)
idf_component_register(SRCS ${WL_SOURCES} ${WL_PORT_SOURCES} INCLUDE_DIRS ${WL_INCLUDE_DIRS} LDFRAGMENTS linker.lf)
target_compile_definitions(${COMPONENT_LIB} PRIVATE ${WL_DEFINITIONS})
# -O2 as retro-go builds its other games (the rest of the image is -Os); rg_setup_compile_options adds the PSRAM
# cache workaround. C++ as ESP-IDF builds it (gnu++2b, no exceptions or RTTI: upstream uses neither)
rg_setup_compile_options(-O2)
