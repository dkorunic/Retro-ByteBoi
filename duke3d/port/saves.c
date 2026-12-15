// Savegames that survive a power cut while they're written (the ByteBoi's power switch cuts power at once), as
// Doom's (patch 16): a save goes to <name>.tmp; once it's whole, the old file becomes <name>.bak, the .tmp
// <name>, and the .bak is removed (FatFs can't rename onto an existing file). At every moment <name> or <name>.bak
// is a complete save; the readers (patch 12: the load and save menus, loading; resume.c) put a .bak back first
// when <name> is missing. A .tmp left by a cut is never read and is replaced by the next save.
#include <stdio.h>
#include <unistd.h>
#include "port.h"

#define NAME_MAX_LEN 64 // the game's save names: 16 at most (saveplayer's fullpathsavefilename); off a deep stack

void port_save_recover(const char *name)
{
    char bak[NAME_MAX_LEN];
    if (snprintf(bak, sizeof(bak), "%s.bak", name) >= (int)sizeof(bak))
        return;
    if (access(name, F_OK) != 0 && access(bak, F_OK) == 0)
        rename(bak, name);
}

FILE *port_save_create(const char *name)
{
    char tmp[NAME_MAX_LEN];
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", name) >= (int)sizeof(tmp))
        return NULL;
    return fopen(tmp, "wb");
}

bool port_save_commit(FILE *f, const char *name)
{
    char tmp[NAME_MAX_LEN], bak[NAME_MAX_LEN];
    snprintf(tmp, sizeof(tmp), "%s.tmp", name); // fits: port_save_create checked
    snprintf(bak, sizeof(bak), "%s.bak", name);
    bool ok = !ferror(f); // the game's writes don't check (dfwrite): a full card shows here
    ok = fclose(f) == 0 && ok;
    port_save_recover(name); // a .bak is now stale, or the only copy, put back as <name>
    remove(bak);
    if (ok && access(name, F_OK) == 0 && rename(name, bak) != 0)
        ok = false; // the old file stays as it was
    if (ok && rename(tmp, name) != 0)
    {
        rename(bak, name); // back as it was
        ok = false;
    }
    remove(ok ? bak : tmp);
    return ok;
}
