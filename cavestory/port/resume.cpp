// A game in progress kept across a power-off, as Doom's, Duke's, Tyrian's, Celeste's and Wolf's: at the power-off
// (port_game_loop, at the top of run_tick: patch 07) the game goes to resume.dat in the save directory as a save
// point keeps it (game_save's profile: the stage, where the player stands, health, weapons, items, flags), behind a
// header, through port_save_create/commit (power-safe). The next start loads it as the title's Load loads a save
// (patch 07) and plays on; the file is removed before it's used: once, and a crash while loading starts afresh the
// time after. The stage starts over as a load's does (its enemies back, the player where they stood). The header's
// version word is FNV-1a over the build's id (port_build_id): another build's file is refused, as its length and
// a profile cut short are.
// Also the platform's views of the game: the PC's STATE lines, the pause screen's keys, the PC's debug steps.
#include <sys/stat.h>
#include "nx.h"
#include "profile.h"
#include "tsc.h"
#include "port.h"

#define MAGIC 0x52535343 // "CSSR"

bool profile_read(FILE *fp, Profile *file); // profile.cpp's (patch 07)
void profile_write(FILE *fp, Profile *file);
int GetCurrentScript(void); // tsc.cpp's: -1 with none running
ScriptInstance *GetCurrentScriptInstance(); // tsc.cpp's: NULL with none running

typedef struct
{
    uint32_t magic, version, length; // length: the profile's bytes after the header
} header_t;

static Profile taken;
static bool is_taken;

static uint32_t version(void)
{
    uint32_t h = 2166136261u;
    for (const char *p = port_build_id(); *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    return h;
}

// In a stage, played: no script running (a cutscene, a text box, a door's: its state isn't in a profile) and the
// player alive. The pause screen and the options are in (the game stands still under them), and so are the
// inventory and the map (a profile holds all they change; the load comes back in play), with no script but the
// inventory's own (ArmsItem.tsc: an item's text, its equip; the map item's)
extern "C" bool port_game_in_progress(void)
{
    if (!game.running || !player || player->dead)
        return false;
    ScriptInstance *s = GetCurrentScriptInstance();
    if (game.mode == GM_NORMAL)
        return !s;
    return (game.mode == GM_INVENTORY || game.mode == GM_MAP_SYSTEM) && (!s || s->pageno == SP_ARMSITEM);
}

extern "C" bool port_resume_store(void)
{
    static char path[512];
    snprintf(path, sizeof(path), "%s", port_path("resume.dat"));
    Profile p;
    if (game_save(&p))
        return false;
    header_t h = {MAGIC, version(), 0};
    FILE *f = port_save_create(path);
    bool ok = f && fwrite(&h, sizeof(h), 1, f) == 1;
    if (ok)
    {
        profile_write(f, &p);
        fseek(f, 0, SEEK_END);
        h.length = (uint32_t)(ftell(f) - (long)sizeof(h));
        ok = fseek(f, 0, SEEK_SET) == 0 && fwrite(&h, sizeof(h), 1, f) == 1;
    }
    ok = f && port_save_commit(f, path, ok && !ferror(f)) && ok;
    printf("Resume: %s\n", ok ? "stored" : "failed to store");
    return ok;
}

// At the start (patch 07): true with a stored game read, for LOAD_GAME. Read whole, then removed (once), then read
// from memory: FatFs (no file locks) frees an open file's clusters
extern "C" bool port_resume_take(void)
{
    FILE *f = fileopen("resume.dat", "rb"); // a .bak put back (port/files.cpp)
    if (!f)
        return false;
    struct stat st;
    long size = fstat(fileno(f), &st) == 0 ? (long)st.st_size : 0;
    uint8_t *file = size > (long)sizeof(header_t) ? (uint8_t *)malloc(size) : NULL;
    bool ok = file && fread(file, size, 1, f) == 1;
    fclose(f);
    remove(port_path("resume.dat"));
    header_t h;
    if (ok)
        memcpy(&h, file, sizeof(h));
    ok = ok && h.magic == MAGIC && h.version == version() && h.length == (uint32_t)(size - sizeof(h));
    FILE *m = ok ? fmemopen(file + sizeof(h), h.length, "rb") : NULL;
    is_taken = m && !profile_read(m, &taken);
    if (m)
        fclose(m);
    free(file);
    printf("Resume: %s\n", is_taken ? "taken" : "refused (another build's, or damaged)");
    return is_taken;
}

extern "C" bool port_resume_taken(void)
{
    return is_taken;
}

// In LOAD_GAME's place, once: as game_load, true on an error
extern "C" bool port_resume_load(void)
{
    is_taken = false;
    bool error = game_load(&taken);
    printf("Resume: %s\n", error ? "failed to load" : "loaded");
    return error;
}

extern "C" void port_where(char *text, size_t size)
{
    if (player && game.mode == GM_NORMAL)
        snprintf(text, size, "mode=%d paused=%d stage=%d x=%d y=%d hp=%d weapon=%d", game.mode, game.paused,
                 game.curmap, player->x >> CSF, player->y >> CSF, player->hp, player->curWeapon);
    else
        snprintf(text, size, "mode=%d paused=%d stage=-1", game.mode, game.paused);
}

extern "C" bool port_pause_screen(void)
{
    return game.paused == GP_PAUSED;
}

extern "C" void port_console(const char *command)
{
    console.Execute(command);
}

// Leaves the stage as a door would: the main loop loads `stage` with the player at tile (x, y)
extern "C" void port_switch_stage(int stage, int x, int y)
{
    if (game.mode != GM_NORMAL)
        return;
    game.switchstage.mapno = stage;
    game.switchstage.playerx = x, game.switchstage.playery = y;
    game.switchstage.eventonentry = 0;
}
