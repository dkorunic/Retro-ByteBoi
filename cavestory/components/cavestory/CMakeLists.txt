# NXEngine (the patched tree tools/patch_retro_go.sh puts in ../../upstream) and port/, as port.cmake lists them
set(CS_SRC ${CMAKE_CURRENT_LIST_DIR}/../../upstream)
include(${CMAKE_CURRENT_LIST_DIR}/../../port/port.cmake)
idf_component_register(SRCS ${CS_SOURCES} ${CS_PORT_SOURCES} INCLUDE_DIRS ${CS_INCLUDE_DIRS} LDFRAGMENTS linker.lf)
# -O2 as retro-go builds its other games (the rest of the image is -Os); rg_setup_compile_options adds the PSRAM
# cache workaround. C++ as ESP-IDF builds it (gnu++2b, no exceptions or RTTI: upstream uses neither)
rg_setup_compile_options(-O2)
# ESP-IDF 5's int32_t is long, and NXEngine mixes it with int (map.h's extern uint32_t tileattr[], map.cpp's unsigned
# int; main.cpp's SDL_Delay(int) overload against SDL_Delay(Uint32)): int again for these sources only, as Duke's.
# Same size and calling convention either way.
target_compile_options(${COMPONENT_LIB} PRIVATE -U__INT32_TYPE__ -D__INT32_TYPE__=int -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int")
