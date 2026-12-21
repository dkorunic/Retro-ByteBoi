// Wolfenstein 3D (Wolf4SDL, Intenseflow) on the ByteBoi: the game's hooks for the shared platform (games/common,
// byteboi_game.h). Its data sets in roms/wolf3d on the SD card (the launcher's tab lists each set's VSWAP file: the
// shareware's VSWAP.WL1, wolf3d/tools/make_data.sh's), its settings, savegames and resume file in retro-go's saves
// folder (saves/wolf3d: upstream's --configdir). The set is the launcher file's extension (--game); without a file,
// upstream picks the first complete set.
#include <ctype.h>
#include <esp_app_desc.h>
#include <rg_system.h>
#include <string.h>
#include "byteboi_game.h"
#include "port.h"

#define SAME(key) ((int)PORT_KEY_##key == (int)RG_KEY_##key)
_Static_assert(SAME(UP) && SAME(RIGHT) && SAME(DOWN) && SAME(LEFT) && SAME(SELECT) && SAME(START) && SAME(MENU) &&
                   SAME(OPTION) && SAME(A) && SAME(B),
               "port.h's keys are retro-go's");
_Static_assert(PORT_AUDIO_RATE == 22050, "--samplerate below");

#define DATA_DIR RG_BASE_PATH_ROMS "/wolf3d"
#define SAVE_DIR RG_BASE_PATH_SAVES "/wolf3d"

// This build (its ELF's SHA-256): a resume file from another is refused (port/resume.cpp: savegames are structs)
const char *port_build_id(void)
{
    static char id[65];
    if (!*id)
        esp_app_get_elf_sha256(id, sizeof(id));
    return id;
}

static int wolf3d_app_main(int argc, char **argv)
{
    static char game[8], dir[RG_PATH_MAX];
    static char *args[16] = {"wolf3d", "--datadir", DATA_DIR, "--configdir", SAVE_DIR, "--res", "320", "200",
                             "--samplerate", "22050"};
    int n = 10;
    const char *rom = rg_system_get_app()->romPath;
    const char *ext = rom && *rom ? rg_extension(rom) : NULL;
    const char *slash = rom ? strrchr(rom, '/') : NULL;
    if (slash && slash - rom < (ptrdiff_t)sizeof(dir)) // the launcher's file's folder: a set copied whole is a subfolder
    {
        memcpy(dir, rom, slash - rom);
        dir[slash - rom] = 0;
        args[2] = dir;
    }
    if (ext && *ext && strlen(ext) < sizeof(game))
    {
        for (int i = 0; ext[i]; i++)
            game[i] = tolower((unsigned char)ext[i]);
        args[n++] = "--game";
        args[n++] = game;
    }
    args[n] = NULL;
    rg_storage_mkdir(SAVE_DIR);
    return wolf3d_main(n, args);
}

void app_main(void)
{
    static const byteboi_game_t game = {
        .name = "Wolfenstein 3D",
        .data_dir = DATA_DIR,
        .data_check = "VSWAP.WL1", // without a file from the launcher: the shareware's
        .check_rom_file = true,    // with one: that set's VSWAP
        .width = PORT_WIDTH,
        .height = PORT_HEIGHT,
        .main = &wolf3d_app_main,
        .shutdown = &port_write_config,
        .in_progress = &port_game_in_progress, // port/resume.cpp: the next start loads it (patch 04)
        .resume_store = &port_resume_store,
    };
    byteboi_game_run(&game);
}
