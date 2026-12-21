// Celeste Classic (ccleste) on the ByteBoi: the game's hooks for the shared platform (games/common, byteboi_game.h).
// Its data in roms/celeste on the SD card (celeste/tools/make_data.sh's: the launcher's Celeste tab lists its
// celeste.p8), the resume file in retro-go's saves folder (saves/celeste). The 128x128 frame is scaled to the panel
// by retro-go (Scaling "Fit": 240x240, centred); its filter starts Off here (nearest neighbour: PICO-8's pixels kept),
// once: the player's own choice in the options stays.
#include <esp_app_desc.h>
#include <rg_system.h>
#include "byteboi_game.h"
#include "port.h"

#define SAME(key) ((int)PORT_KEY_##key == (int)RG_KEY_##key)
_Static_assert(SAME(UP) && SAME(RIGHT) && SAME(DOWN) && SAME(LEFT) && SAME(SELECT) && SAME(START) && SAME(MENU) &&
                   SAME(OPTION) && SAME(A) && SAME(B),
               "port.h's keys are retro-go's");

#define DATA_DIR RG_BASE_PATH_ROMS "/celeste"
#define SAVE_DIR RG_BASE_PATH_SAVES "/celeste"

// This build (its ELF's SHA-256): a resume file from another is refused (port/resume.c: the state holds a pointer)
const char *port_build_id(void)
{
    static char id[65];
    if (!*id)
        esp_app_get_elf_sha256(id, sizeof(id));
    return id;
}

static int celeste_app_main(int argc, char **argv)
{
    if (rg_settings_get_number(NS_APP, "DispFilter", -1) < 0) // never set: retro-go's default smooths
        rg_display_set_filter(RG_DISPLAY_FILTER_OFF);
    static char *args[] = {"celeste", DATA_DIR, SAVE_DIR, NULL};
    return celeste_main(3, args);
}

void app_main(void)
{
    static const byteboi_game_t game = {
        .name = "Celeste",
        .data_dir = DATA_DIR,
        .data_check = "gfx.bmp",
        .width = PORT_WIDTH,
        .height = PORT_HEIGHT,
        .main = &celeste_app_main,
        .in_progress = &port_game_in_progress, // port/resume.c: the next start loads it
        .resume_store = &port_resume_store,
        .audio_read = &port_audio_read, // port/audio.c: the music, from the card
    };
    byteboi_game_run(&game);
}
