# chocolate_duke3D (the patched tree tools/patch_retro_go.sh puts in ../../chocolate) and port/, as port.cmake lists them
set(DUKE_SRC ${CMAKE_CURRENT_LIST_DIR}/../../chocolate)
include(${CMAKE_CURRENT_LIST_DIR}/../../port/port.cmake)
idf_component_register(SRCS ${DUKE_SOURCES} INCLUDE_DIRS ${DUKE_INCLUDE_DIRS} LDFRAGMENTS linker.lf)
# -O2 as retro-go builds its other games (the rest of the image is -Os); rg_setup_compile_options adds the PSRAM
# cache workaround, which code reading and writing PSRAM, as all of this does, needs on the ESP32
rg_setup_compile_options(-O2 ${DUKE_COMPILE_OPTIONS})
# chocolate_duke3D spells the same 32-bit types int32_t in one place and int in another (and uint32_t, unsigned int):
# one type on x86, and on ESP-IDF 4's Xtensa GCC, but ESP-IDF 5's makes int32_t a long, and the mismatches errors.
# newlib's int32_t is __INT32_TYPE__: int again, for these sources only. Same size and calling convention either way.
target_compile_options(${COMPONENT_LIB} PRIVATE -U__INT32_TYPE__ -D__INT32_TYPE__=int -U__UINT32_TYPE__ "-D__UINT32_TYPE__=unsigned int")
target_link_options(${COMPONENT_LIB} INTERFACE ${DUKE_LINK_OPTIONS})
# linker.lf places engine.c's hot functions by section name, .text.<function>: no clones under other names
# (maskwallscan$constprop$0, parascan$isra$0, transmaskvline$part$0), which a fragment can't name
set_property(SOURCE ${DUKE_SRC}/Engine/src/engine.c APPEND PROPERTY COMPILE_OPTIONS
    -fno-ipa-cp -fno-ipa-sra -fno-partial-inlining)
# mv_mix.c's likewise: its resamplers (MV_cubic16$isra$0, MV_cubic8to16$isra$0), per sample in the mixers
set_property(SOURCE ${DUKE_SRC}/Game/src/audiolib/mv_mix.c APPEND PROPERTY COMPILE_OPTIONS
    -fno-ipa-cp -fno-ipa-sra -fno-partial-inlining)
