# What the port builds of chocolate_duke3D (paths in DUKE_SRC, the patched copy tools/patch_duke.sh makes) and how:
# shared by the firmware's component (components/duke3d) and the PC build (tools/pc/CMakeLists.txt).
# Left out: display.c, dsl.c and midi/sdl_midi.c (SDL; port/ replaces them) and the networking but dummy_multi.c
# (single player; unix_compat.h's USER_DUMMY_NETWORK makes network.c a stub), and audiolib/usrhooks.c (sounds.c
# has its own USRHOOKS_*).
set(DUKE_PORT_DIR ${CMAKE_CURRENT_LIST_DIR})
set(DUKE_SOURCES
    Engine/src/cache.c Engine/src/draw.c Engine/src/dummy_multi.c Engine/src/engine.c Engine/src/filesystem.c
    Engine/src/fixedPoint_math.c Engine/src/network.c Engine/src/tiles.c
    Game/src/actors.c Game/src/animlib.c Game/src/config.c Game/src/console.c Game/src/control.c
    Game/src/cvar_defs.c Game/src/cvars.c Game/src/game.c Game/src/gamedef.c Game/src/global.c Game/src/keyboard.c
    Game/src/menues.c Game/src/player.c Game/src/premap.c Game/src/rts.c Game/src/scriplib.c Game/src/sector.c
    Game/src/sounds.c
    Game/src/audiolib/fx_man.c Game/src/audiolib/ll_man.c Game/src/audiolib/multivoc.c Game/src/audiolib/mv_mix.c
    Game/src/audiolib/mvreverb.c Game/src/audiolib/nodpmi.c Game/src/audiolib/pitch.c Game/src/audiolib/user.c)
list(TRANSFORM DUKE_SOURCES PREPEND ${DUKE_SRC}/)
# The music player, prboom-go's (port/music.c): its OPL MIDI player, DOSBox's OPL emulator, its MIDI file reader.
# Its directory in the retro-go tree (the firmware's: duke3d/ is in it), or DUKE_OPL_DIR (the PC build's).
if(NOT DUKE_OPL_DIR)
    set(DUKE_OPL_DIR ${CMAKE_CURRENT_LIST_DIR}/../../prboom-go/components/prboom)
endif()
foreach(file oplplayer opl opl_queue dbopl midifile)
    list(APPEND DUKE_SOURCES ${DUKE_OPL_DIR}/${file}.c)
endforeach()
# Upstream's code, upstream's warnings: silenced. -fpermissive: GCC 14 made its implicit declarations errors.
set_property(SOURCE ${DUKE_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -w -fpermissive)
# premap.c is miscompiled with optimisation (upstream's Makefile.am builds it -O0 too)
set_property(SOURCE ${DUKE_SRC}/Game/src/premap.c APPEND PROPERTY COMPILE_OPTIONS -O0)
# engine.c defines the engine's globals (build.h's EXTERN is empty there): -fno-common makes each one its own
# .bss.<name> section, which the firmware's linker.lf places by name (the renderer's hot ones in internal RAM), and
# ASan can guard. The other files' tentative definitions of them, still COMMON, merge into these.
set_property(SOURCE ${DUKE_SRC}/Engine/src/engine.c APPEND PROPERTY COMPILE_OPTIONS -fno-common)
# The platform calls the game's main() duke_main()
set_property(SOURCE ${DUKE_SRC}/Game/src/game.c APPEND PROPERTY COMPILE_DEFINITIONS main=duke_main)
list(APPEND DUKE_SOURCES
    ${DUKE_PORT_DIR}/audio.c ${DUKE_PORT_DIR}/input.c ${DUKE_PORT_DIR}/music.c ${DUKE_PORT_DIR}/paths.c
    ${DUKE_PORT_DIR}/resume.c ${DUKE_PORT_DIR}/saves.c
    ${DUKE_PORT_DIR}/video.c)
# music.c includes oplplayer.h; only it: PrBoom's headers share names with the game's (config.h, sounds.h)
set_property(SOURCE ${DUKE_PORT_DIR}/music.c APPEND PROPERTY INCLUDE_DIRECTORIES ${DUKE_OPL_DIR})
# port/ first: its SDL.h stands in for SDL's. Not Game/src/audiolib: its assert.h would shadow the C library's
set(DUKE_INCLUDE_DIRS ${DUKE_PORT_DIR} ${DUKE_SRC}/Engine/src ${DUKE_SRC}/Game/src)
# -fcommon: display.h defines _argc/_argv and cache.c and filesystem.c both game_dir, the pre-GCC 10 way.
# The engine casts pointers to int32_t and type-puns throughout: 32-bit only (the ESP32's, or -m32), no strict
# aliasing. Its fixed-point maths, after Ken Silverman's x86 assembly, counts on wrapping signed overflow: -fwrapv.
set(DUKE_COMPILE_OPTIONS -DPLATFORM_UNIX -fcommon -fno-strict-aliasing -fno-aggressive-loop-optimizations -fwrapv)
# port/paths.c
set(DUKE_WRAPPED_FILE_CALLS open fopen access stat unlink remove rename mkdir opendir)
list(TRANSFORM DUKE_WRAPPED_FILE_CALLS PREPEND -Wl,--wrap= OUTPUT_VARIABLE DUKE_LINK_OPTIONS)
