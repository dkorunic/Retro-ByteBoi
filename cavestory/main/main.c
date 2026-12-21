// Cave Story (NXEngine 1.0.0.6, Caitlin Shaw) on the ByteBoi: the game's hooks for the shared platform (games/common,
// byteboi_game.h). Its data in roms/cavestory on the SD card (cavestory/tools/make_data.sh's bundle: the stages,
// sprites, sounds extracted from the freeware Doukutsu.exe), its settings, profiles and resume file in retro-go's
// saves folder (saves/cavestory). The frame is the game's own 320x240 in RGB565, the whole screen.
#include <esp_app_desc.h>
#include <rg_system.h>
#include "byteboi_game.h"
#include "port.h"

#define SAME(key) ((int)PORT_KEY_##key == (int)RG_KEY_##key)
_Static_assert(SAME(UP) && SAME(RIGHT) && SAME(DOWN) && SAME(LEFT) && SAME(SELECT) && SAME(START) && SAME(MENU) &&
                   SAME(OPTION) && SAME(A) && SAME(B),
               "port.h's keys are retro-go's");
_Static_assert(PORT_AUDIO_RATE == 22050, "games/common's rate");

#define DATA_DIR RG_BASE_PATH_ROMS "/cavestory"
#define SAVE_DIR RG_BASE_PATH_SAVES "/cavestory"

// This build (its ELF's SHA-256): a resume file from another is refused (port/resume.cpp)
const char *port_build_id(void)
{
    static char id[65];
    if (!*id)
        esp_app_get_elf_sha256(id, sizeof(id));
    return id;
}

static int cavestory_app_main(int argc, char **argv)
{
    rg_storage_mkdir(SAVE_DIR);
    return cavestory_main(DATA_DIR, SAVE_DIR);
}

void app_main(void)
{
    // No shutdown hook: NXEngine writes settings.dat as each one changes (power-safe: patch 06)
    static const byteboi_game_t game = {
        .name = "Cave Story",
        .data_dir = DATA_DIR,
        .data_check = "stage.dat",
        .width = PORT_WIDTH,
        .height = PORT_HEIGHT,
        .rgb565 = true,
        .main = &cavestory_app_main,
        .in_progress = &port_game_in_progress, // port/resume.cpp: the next start loads it (patch 07)
        .resume_store = &port_resume_store,
        .audio_read = &port_audio_read, // Organya's beats, outside the mixer (patch 04)
    };
    byteboi_game_run(&game);
}
