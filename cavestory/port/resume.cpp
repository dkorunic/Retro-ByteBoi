// The game's state for the platform: where it is (the PC's STATE lines) and a debug stage switch (the PC's heap
// step). C++: NXEngine's globals.
#include "nx.h"
#include "port.h"

extern "C" void port_where(char *text, size_t size)
{
    if (player && game.mode == GM_NORMAL)
        snprintf(text, size, "mode=%d stage=%d x=%d y=%d hp=%d weapon=%d", game.mode, game.curmap,
                 player->x >> CSF, player->y >> CSF, player->hp, player->curWeapon);
    else
        snprintf(text, size, "mode=%d stage=-1", game.mode);
}

// A game to resume: Task 3's (none yet)
extern "C" bool port_game_in_progress(void) { return false; }
extern "C" bool port_resume_store(void) { return false; }

// Leaves the stage as a door would: the main loop loads `stage` with the player at tile (x, y)
extern "C" void port_switch_stage(int stage, int x, int y)
{
    if (game.mode != GM_NORMAL)
        return;
    game.switchstage.mapno = stage;
    game.switchstage.playerx = x, game.switchstage.playery = y;
    game.switchstage.eventonentry = 0;
}
