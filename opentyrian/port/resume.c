// A game in progress kept across a power-off, as Doom's and Duke's (duke3d/port/resume.c). Tyrian saves only between
// levels, and keeps the state at each level's start itself ("LAST LEVEL", slot 11, 22 for two players: what a death
// goes back to). So the resume is that slot: in a level, the save the level's start wrote; at the Game Menu, saved
// there first, as the next level's start would; between the two (the level's end, the episode script's text pages:
// the next section in mainLevel) likewise, as the Game Menu would. Then a record (resume.txt, the slot) next to the
// saves. The next start empties the record before it loads the slot (opentyr.c, patch 06): once, and a crash while
// loading starts afresh the time after. Where the game is, port_where, is set by patches 06 and 08 in the game's code.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "config.h"
#include "file.h"
#include "logging.h"
#include "varz.h"
#include "port.h"

#define RECORD "resume.txt"

int port_where = PORT_AT_TITLE;

static int resume_slot(void)
{
    return twoPlayerMode ? 22 : 11;
}

bool port_game_in_progress(void)
{
    return port_where != PORT_AT_TITLE;
}

static bool write_record(const char *text)
{
    File f = userFileOpen(RECORD, "wb");
    if (!f.error && *text)
        fileWrite(&f, text, strlen(text));
    bool ok = !f.error;
    fileClose(&f); // patch 02: put in place whole
    return ok && !f.error;
}

bool port_resume_store(void)
{
    if (!port_game_in_progress())
        return false;
    if (port_where == PORT_AT_MENU)
        port_menu_settle();
    if (port_where == PORT_AT_MENU || port_where == PORT_BETWEEN_LEVELS)
        JE_saveGame(resume_slot(), "LAST LEVEL    ");
    char text[8];
    snprintf(text, sizeof(text), "%d\n", resume_slot());
    bool ok = write_record(text);
    logInfo("Resume: %s slot %d", ok ? "stored" : "failed to store", resume_slot());
    return ok;
}

void port_complete_level(void)
{
    if (port_where == PORT_IN_LEVEL)
        reallyEndLevel = true; // JE_main's level loop leaves for start_level, as at the level's end
}

int port_resume_take(void)
{
    if (!userFileExists(RECORD))
        return 0;
    char text[8] = "";
    File f = userFileOpen(RECORD, "rb");
    if (!f.error)
        fileReadAtMost(&f, text, sizeof(text) - 1);
    fileClose(&f);
    int slot = atoi(text);
    if (!slot || !write_record("")) // emptied first: once
        return 0;
    if ((slot != 11 && slot != 22) || saveFiles[slot - 1].level == 0)
        return 0;
    logInfo("Resume: loading slot %d", slot);
    return slot;
}
