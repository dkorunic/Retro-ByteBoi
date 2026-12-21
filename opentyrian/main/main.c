// OpenTyrian on the ByteBoi: the game's hooks for the shared platform (games/common, byteboi_game.h). Tyrian 2.1's
// data in roms/tyrian on the SD card (the launcher's Tyrian tab lists its tyrian.exe), its configuration and saves in
// retro-go's saves folder (saves/opentyrian: file.c's user directory, $XDG_CONFIG_HOME/opentyrian).
#include <stdlib.h>
#include <rg_system.h>
#include "byteboi_game.h"
#include "port.h"

void saveConfiguration(void); // the game's (config.c): tyrian.cfg and opentyrian.cfg
int opentyrian_main(int argc, char **argv);

#define SAME(key) ((int)PORT_KEY_##key == (int)RG_KEY_##key)
_Static_assert(SAME(UP) && SAME(RIGHT) && SAME(DOWN) && SAME(LEFT) && SAME(SELECT) && SAME(START) && SAME(MENU) &&
                   SAME(OPTION) && SAME(A) && SAME(B),
               "port.h's keys are retro-go's");

#define DATA_DIR RG_BASE_PATH_ROMS "/tyrian"

static int tyrian_main(int argc, char **argv)
{
    setenv("XDG_CONFIG_HOME", RG_BASE_PATH_SAVES, 1);
    static char *args[] = {"opentyrian", "-t", DATA_DIR, NULL};
    return opentyrian_main(3, args);
}

// Power-off, auto-sleep and retro-go's Quit: the settings changed in the game's menus (its own Quit saves them too)
static void tyrian_shutdown(void)
{
    saveConfiguration();
}

void app_main(void)
{
    static const byteboi_game_t game = {
        .name = "OpenTyrian",
        .data_dir = DATA_DIR,
        .data_check = "tyrian1.lvl",
        .width = PORT_WIDTH,
        .height = PORT_HEIGHT,
        .main = &tyrian_main,
        .shutdown = &tyrian_shutdown,
        .in_progress = &port_game_in_progress, // port/resume.c: the next start loads it (patch 06)
        .resume_store = &port_resume_store,
    };
    byteboi_game_run(&game);
}
