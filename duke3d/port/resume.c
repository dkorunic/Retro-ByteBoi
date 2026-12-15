// A game in progress kept across a power-off, as Doom's (prboom-go's main.c, patch 11): the platform's power-off
// saves it in slot 10 (patch 11: gameR.sav, past the menu's ten), then writes a record next to it. The next start
// removes the record before it loads the save (duke_main's "/10"): a crash while loading starts afresh the time
// after, not here again. The record names the GRP played (the launcher's, or "" for the game's own search): a save
// loaded with another GRP's script and art could crash, so a start with another one leaves the record for its own.
// Relative paths: under the data directory (paths.c), with the game's saves.
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "duke3d.h"
#include "port.h"

#define RESUME_SLOT 10
#define RESUME_SAVE "gameR.sav"
#define RESUME_RECORD "resume.txt"

static const char *grp_played(void)
{
    const char *grp = port_grp_file();
    return grp ? grp : "";
}

bool port_game_in_progress(void)
{
    struct player_struct *p = &ps[myconnectindex];
    return (p->gm & (MODE_GAME | MODE_DEMO | MODE_EOL | MODE_RESTART | MODE_END)) == MODE_GAME && ud.recstat != 2 &&
           ud.multimode < 2 && sprite[p->i].extra > 0;
}

// The save first, then the record (a failed save leaves none); the old save removed first, so a failed save
// can't leave it behind to be recorded. A cut while saving loses only the resume.
bool port_resume_store(void)
{
    if (!port_game_in_progress())
        return false;
    remove(RESUME_SAVE);
    remove(RESUME_SAVE ".bak"); // saves.c's: a failed save must leave no older one behind to record
    saveplayer(RESUME_SLOT);
    FILE *f = access(RESUME_SAVE, F_OK) == 0 ? fopen(RESUME_RECORD, "w") : NULL;
    bool ok = f && fprintf(f, RESUME_SAVE "\n%s\n", grp_played()) > 0;
    return f && fclose(f) == 0 && ok;
}

bool port_resume_take(void)
{
    static char grp[512]; // the record's second line
    port_save_recover(RESUME_SAVE);
    FILE *f = fopen(RESUME_RECORD, "r");
    if (!f)
        return false;
    bool ours = fgets(grp, sizeof(grp), f) && fgets(grp, sizeof(grp), f) && // a record without one: not used
                !strcmp(strtok(grp, "\n") ? grp : "", grp_played());
    fclose(f);
    return ours && remove(RESUME_RECORD) == 0 && access(RESUME_SAVE, F_OK) == 0;
}
