# What the port builds of NXEngine (CS_SRC: the patched copy tools/patch_cavestory.sh makes) and how: shared by the
# firmware's component (components/cavestory) and the PC build (tools/pc/CMakeLists.txt). Upstream's Makefile's
# objects but the extractor (extract/: the data bundle is extracted on the PC), platform/ and platform.cpp
# (port/files.cpp has its fileopen).
set(CS_PORT_DIR ${CMAKE_CURRENT_LIST_DIR})
set(CS_SOURCES
    ai/ai ai/almond/almond ai/balrog_common ai/boss/balfrog ai/boss/ballos ai/boss/core ai/boss/heavypress
    ai/boss/ironhead ai/boss/omega ai/boss/sisters ai/boss/undead_core ai/boss/x ai/egg/egg ai/egg/egg2
    ai/egg/igor ai/final_battle/balcony ai/final_battle/doctor ai/final_battle/doctor_common
    ai/final_battle/doctor_frenzied ai/final_battle/final_misc ai/final_battle/misery ai/final_battle/sidekicks
    ai/first_cave/first_cave ai/hell/ballos_misc ai/hell/ballos_priest ai/hell/hell ai/IrregularBBox
    ai/last_cave/last_cave ai/maze/balrog_boss_missiles ai/maze/critter_purple ai/maze/gaudi ai/maze/labyrinth_m
    ai/maze/maze ai/maze/pooh_black ai/npc/balrog ai/npc/curly ai/npc/curly_ai ai/npc/misery ai/npc/npcguest
    ai/npc/npcplayer ai/npc/npcregu ai/oside/oside ai/plantation/plantation ai/sand/curly_boss ai/sand/puppy
    ai/sand/sand ai/sand/toroko_frenzied ai/sym/smoke ai/sym/sym ai/village/balrog_boss_running
    ai/village/ma_pignon ai/village/village ai/weapons/blade ai/weapons/bubbler ai/weapons/fireball
    ai/weapons/missile ai/weapons/nemesis ai/weapons/polar_mgun ai/weapons/snake ai/weapons/spur
    ai/weapons/weapons ai/weapons/whimstar ai/weed/balrog_boss_flying ai/weed/frenzied_mimiga ai/weed/weed
    autogen/AssignSprites autogen/objnames caret common/BList common/bufio common/DBuffer common/DString
    common/FileBuffer common/InitList common/misc common/stat common/StringList console debug endgame/credits
    endgame/CredReader endgame/island endgame/misc floattext game graphics/font graphics/graphics
    graphics/nxsurface graphics/palette graphics/safemode graphics/sprites graphics/tileset input intro/intro
    intro/title inventory main map map_system niku object ObjManager p_arms pause/dialog pause/message
    pause/objects pause/options pause/pause player playerstats profile replay screeneffect settings
    siflib/sectSprites siflib/sectStringArray siflib/sif siflib/sifloader slope sound/org sound/pxt sound/sound
    sound/sslib stageboss stagedata statusbar TextBox/ItemImage TextBox/SaveSelect TextBox/StageSelect
    TextBox/TextBox TextBox/YesNoPrompt trig tsc)
list(TRANSFORM CS_SOURCES PREPEND ${CS_SRC}/)
list(TRANSFORM CS_SOURCES APPEND .cpp)
# Upstream's code, upstream's warnings: silenced
set_property(SOURCE ${CS_SOURCES} APPEND PROPERTY COMPILE_OPTIONS -w)
set(CS_PORT_SOURCES ${CS_PORT_DIR}/sdl.c ${CS_PORT_DIR}/input.c ${CS_PORT_DIR}/files.cpp ${CS_PORT_DIR}/saves.c
    ${CS_PORT_DIR}/resume.cpp ${CS_PORT_DIR}/music.cpp)
# port/ first: its SDL/SDL.h stands in for SDL 1.2's (<SDL/SDL.h>; settings.cpp's <SDL.h> from port/SDL)
set(CS_INCLUDE_DIRS ${CS_PORT_DIR} ${CS_PORT_DIR}/SDL ${CS_SRC})
