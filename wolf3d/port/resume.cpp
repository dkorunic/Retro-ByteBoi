// A game in progress kept across a power-off, as Doom's, Duke's, Tyrian's and Celeste's: at the power-off
// (port_game_loop, at the top of a PlayLoop frame: patch 04) the game goes to resume.sav in the config directory
// (saves and settings: --configdir) as upstream's savegames hold it (SaveTheGame), behind a header, through
// port_save_create/commit (power-safe). The next start loads it before the title (port_game_start, at DemoLoop's
// start: patch 04) as the menu's Load Game does and plays on; the file is removed before it's used: once, and a
// crash while loading starts afresh the time after. A savegame is the structs as they are in memory, so a file from
// another build, or stored with another data set (savegames are per set: savegam?.<extension>), is refused: its
// version word is FNV-1a over the build's id (port_build_id) and the data's extension.
// Also the next-weapon binding C+A (port/input.c) needs, made at the start, and the settings' write at a power-off.
#include <sys/stat.h>
#include <unistd.h>
#include "wl_def.h"
#include "port.h"

#define MAGIC 0x52534c57 // "WLSR"
#define KEY_NEXT_WEAPON KEYD_MWHEELDOWN // port/input.c's C+A

typedef struct
{
    uint32_t magic, version;
} header_t;

static char path[sizeof(configdir) + 16];

void WriteConfig(void); // wl_main.cpp's

static uint32_t version(void)
{
    uint32_t h = 2166136261u;
    for (const char *p = port_build_id(); *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    for (const char *p = extension; *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    return h;
}

static const char *resume_path(void)
{
    snprintf(path, sizeof(path), "%s/resume.sav", configdir);
    return path;
}

void port_where(char *text, size_t size)
{
    if (ingame && player && !demoplayback)
        snprintf(text, size, "map=%d x=%d y=%d angle=%d health=%d weapon=%d", gamestate.mapon, (int)player->x,
                 (int)player->y, (int)player->angle, (int)gamestate.health, (int)gamestate.weapon);
    else
        snprintf(text, size, "map=-1");
}

// In a level, played: PlayLoop sets ex_stillplaying and leaves on any other. The main menu opened from the level
// blocks PlayLoop with this still true: its wait loop calls port_game_loop too (patch 09); a submenu's doesn't, and
// there the power-off waits games/common's 15 s for one, then goes without. Between levels too (patch 10: the
// intermission's wait ends on a due power-off, the next level loads and its first frame stores it)
bool port_between_levels;

bool port_game_in_progress(void)
{
    return ((ingame && playstate == ex_stillplaying) || port_between_levels) && !demoplayback && *configdir;
}

void port_complete_level(void)
{
    if (ingame && playstate == ex_stillplaying)
        playstate = ex_completed; // as the elevator's switch (and the debug keys' Tab+E)
}

bool port_resume_store(void)
{
    header_t h = {MAGIC, version()};
    mkdir(configdir, 0777); // made at the first settings' write; this may come first
    FILE *f = port_save_create(resume_path());
    bool ok = f && fwrite(&h, sizeof(h), 1, f) == 1 && SaveTheGame(f, 0, 0);
    ok = f && port_save_commit(f, path, ok) && ok;
    printf("Resume: %s\n", ok ? "stored" : "failed to store");
    return ok;
}

// At DemoLoop's start: true with a stored game loaded (loadedgame set), for DemoLoop's GameLoop
static bool config_read; // InitGame's ReadConfig ran: until then the settings are zeros (sound off), not the user's

bool port_game_start(void)
{
    config_read = true;
    if (buttonscan[bt_nextweapon] == sc_None) // the settings' own binding stays
        buttonscan[bt_nextweapon] = KEY_NEXT_WEAPON;
    if (!*configdir)
        return false;
    port_save_recover(resume_path());
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    // Read whole, then removed (once), then loaded from memory: FatFs (no file locks) frees an open file's clusters
    struct stat st;
    long size = fstat(fileno(f), &st) == 0 ? (long)st.st_size : 0;
    uint8_t *file = size > (long)sizeof(header_t) ? (uint8_t *)malloc(size) : NULL;
    bool ok = file && fread(file, size, 1, f) == 1;
    fclose(f);
    remove(path);
    header_t h;
    if (ok)
        memcpy(&h, file, sizeof(h));
    ok = ok && h.magic == MAGIC && h.version == version();
    FILE *m = ok ? fmemopen(file + sizeof(h), size - sizeof(h), "rb") : NULL;
    if (m)
    {
        loadedgame = true;
        ok = LoadTheGame(m, 0, 0); // false: its message shown, loadedgame cleared
        fclose(m);
    }
    free(file);
    ok = ok && m;
    printf("Resume: %s\n", ok ? "loaded" : "refused (another build's or set's, or damaged)");
    if (ok)
        EnableEndGameMenuItem(); // as the menu's Load Game: End Game in place of View Scores
    return ok;
}

// Power-off, auto-sleep and retro-go's Quit: the settings (upstream writes them at its own Quit only, and not on
// an error); not before they were read (a set that fails its check quits from InitGame)
void port_write_config(void)
{
    if (*configdir && config_read)
        WriteConfig();
}
