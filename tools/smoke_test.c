// Runs PrBoom (the firmware's patched sources, tools/pc_platform.c) under ASan/UBSan; built and run by smoke_test.sh.
//   smoke_test <iwad> attract   the title screens and demos, as when the ByteBoi is left alone: every demo, to its end
//   smoke_test <iwad> play      4 maps at the hardest skill with random input; on each, a savegame stored at the
//                               start and loaded back later must bring back the same player and level time, also
//                               after a simulated power cut (patch 16): between its renames, or during its write
//   smoke_test <iwad> resume-store, then resume-load: the firmware's resume (patch 11): random play, a save at
//                               once (G_SaveGameNow, patch 10) to slot 99, then a fresh start with -loadgame 99, as
//                               the next boot does, must be in that game: the same player and level time
//   smoke_test <iwad> maps      every map in the IWAD, 10 s each at the hardest skill with random input
//   smoke_test <iwad> demo <lump>  demo mode, as -playdemo: the demo to its end marker, then PrBoom's own exit
//                               (I_SafeExit(0)); for a vanilla (1.9) demo, exactly as many tics as the lump holds
//   smoke_test <iwad> soak <seconds> <seed>  the ByteBoi's buttons at random for that long (game time), seeded: a
//                               random map and skill every 2 minutes, Doom's menu in reach (closed after 10 s open).
//                               Its Quit is too (A confirms it): the run then ends early. Either way, the game time
//                               played goes to soak.ms (smoke_test.sh runs again for the time left)
// Fails on any sanitizer report, engine error (I_Error) or check below.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <doomstat.h>
#include <d_event.h>
#include <g_game.h>
#include <p_mobj.h>
#include <w_wad.h>
#include <unistd.h>
#include <limits.h>

#include "pc_platform.h"

#define CHECK(cond) do { if (!(cond)) { fprintf(stderr, "FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); exit(1); } } while (0)
#define SECONDS(s) ((s) * TICRATE)

static int frames, colourful, demos, prev_demoplayback;

// A frame with more than a few colours: the picture isn't blank or a flat fill
static void frame(const uint8_t *pixels, const uint16_t *palette)
{
    static uint8_t seen[256];
    int count = 0;
    memset(seen, 0, sizeof(seen));
    for (int i = 0; i < SCREENWIDTH * SCREENHEIGHT; i += 7)
        count += !seen[pixels[i]]++;
    frames++;
    colourful += count > 16;
}

static void count_demos(void)
{
    demos += demoplayback && !prev_demoplayback;
    prev_demoplayback = demoplayback;
}

static void attract(int tic)
{
    count_demos();
    int cycle = gamemode == retail ? 4 : 3; // DEMO1-3, Ultimate Doom also DEMO4 (Freedoom's are 1-10 minutes each)
    if (demos <= cycle)
    {
        CHECK(tic < SECONDS(60 * 60));
        return;
    }
    fprintf(stderr, "attract: %d frames (%d with a picture), %d demos played through, %d minutes\n", frames, colourful,
            cycle, tic / SECONDS(60));
    CHECK(frames >= tic && colourful > frames * 9 / 10);
    exit(0);
}

// Random play on each map: keys change every 15 tics (never the menu or the automap)
static const int *const keys[] = {&key_up, &key_down, &key_left, &key_right, &key_fire, &key_use, &key_speed, &key_strafe};
#define NUM_KEYS (int)(sizeof(keys) / sizeof(*keys))
static int held[NUM_KEYS];

static void release_keys(void)
{
    for (int k = 0; k < NUM_KEYS; k++)
        if (held[k])
            pc_key(*keys[k], held[k] = 0);
}

static struct { int map, episode; } maps[4];
static struct { fixed_t x, y; angle_t angle; int health, ammo, leveltime, map; } saved;
static int map_index = -1, map_start, saved_count, loaded_count, moved_count, written_at = -1;
#define MAP_TICS SECONDS(45)
#define SAVE_AT SECONDS(4)   // standing still since the map started: monsters still asleep
#define LOAD_AT SECONDS(40)  // after random play, keys released a second before

// Slot 0's savegame file name, with a suffix (patch 16's .tmp, .bak)
static const char *save_file(char *path, size_t size, const char *suffix)
{
    char name[PATH_MAX + 1];
    G_SaveGameName(name, sizeof(name), 0, false);
    snprintf(path, size, "%s%s", name, suffix);
    return path;
}

static void play(int tic)
{
    const player_t *p = &players[consoleplayer];
    int t = tic - map_start;

    if (tic < TICRATE) // the title screen first: the startup's D_DoAdvanceDemo would cancel a new game
        return;
    if (map_index < 0) // the IWAD is loaded by now: Doom II (MAPxx) or Doom (ExMy) maps
    {
        static const int doom2[4][2] = {{1, 1}, {2, 1}, {11, 1}, {20, 1}}, doom1[4][2] = {{1, 1}, {2, 1}, {1, 2}, {1, 3}};
        for (int i = 0; i < 4; i++)
        {
            maps[i].map = (gamemode == commercial ? doom2 : doom1)[i][0];
            maps[i].episode = (gamemode == commercial ? doom2 : doom1)[i][1];
        }
    }
    if (map_index < 0 || t == MAP_TICS)
    {
        release_keys();
        if (++map_index == 4)
        {
            fprintf(stderr, "play: %d maps, %d frames (%d with a picture), %d saves loaded back (%d after moving away)\n",
                    map_index, frames, colourful, loaded_count, moved_count);
            CHECK(colourful > frames * 9 / 10 && loaded_count == 4 && moved_count >= 3);
            exit(0);
        }
        G_DeferedInitNew(sk_hard, maps[map_index].episode, maps[map_index].map);
        map_start = tic;
        return;
    }
    if (t == 2)
        CHECK(gamestate == GS_LEVEL && gamemap == maps[map_index].map && gameepisode == maps[map_index].episode);

    if (t == SAVE_AT)
        G_SaveGame(0, "smoke test");
    if (gameaction == ga_savegame) // this tic's G_Ticker stores it first thing: the state now is the saved one
    {
        saved.x = p->mo->x;
        saved.y = p->mo->y;
        saved.angle = p->mo->angle;
        saved.health = p->health;
        saved.ammo = p->ammo[am_clip];
        saved.leveltime = leveltime;
        saved.map = gamemap;
        saved_count++;
        written_at = t + 1;
    }
    char file[PATH_MAX + 5], other[PATH_MAX + 5];
    if (t == written_at) // written in the last tic: whole, no .tmp or .bak left (from map 2 on, it replaced one)
        CHECK(access(save_file(file, sizeof(file), ""), F_OK) == 0 &&
              access(save_file(file, sizeof(file), ".tmp"), F_OK) != 0 &&
              access(save_file(file, sizeof(file), ".bak"), F_OK) != 0);
    if (t == LOAD_AT - 1 && map_index == 1) // cut between M_WriteFile's renames: only <name>.bak is left
        CHECK(rename(save_file(file, sizeof(file), ""), save_file(other, sizeof(other), ".bak")) == 0);
    if (t == LOAD_AT - 1 && map_index == 2) // cut during a later write: a partial .tmp beside the save, never read
    {
        FILE *f = fopen(save_file(file, sizeof(file), ".tmp"), "wb");
        CHECK(f && fputs("partial", f) >= 0 && fclose(f) == 0);
    }
    if (t == LOAD_AT)
        moved_count += p->mo->x != saved.x || p->mo->y != saved.y; // so the load has something to undo
    if (t == LOAD_AT)
        G_LoadGame(0, true); // loads first thing in this tic's G_Ticker, then the tic runs, nobody moving
    if (t == LOAD_AT + 1)
    {
        CHECK(saved_count == map_index + 1);
        CHECK(gamemap == saved.map && leveltime == saved.leveltime + 1);
        CHECK(p->mo->x == saved.x && p->mo->y == saved.y && p->mo->angle == saved.angle);
        CHECK(p->health == saved.health && p->ammo[am_clip] == saved.ammo);
        loaded_count++;
    }

    if (t > SAVE_AT + 2 && t < LOAD_AT - TICRATE && t % 15 == 0)
        for (int k = 0; k < NUM_KEYS; k++)
        {
            int down = rand() % 3 == 0;
            if (down != held[k])
                pc_key(*keys[k], held[k] = down);
        }
    if (t == LOAD_AT - TICRATE)
        release_keys();
}

// Every map: ExMy or MAPxx, those the IWAD has
static int next_map(int *episode, int *map)
{
    char name[9];
    while (++*map <= (gamemode == commercial ? 32 : 9) || (gamemode != commercial && ++*episode <= 4 && (*map = 1)))
    {
        if (gamemode == commercial)
            snprintf(name, sizeof(name), "MAP%02d", *map);
        else
            snprintf(name, sizeof(name), "E%dM%d", *episode, *map);
        if (W_CheckNumForName(name) >= 0)
            return 1;
    }
    return 0;
}

static void all_maps(int tic)
{
    static int episode = 1, map, count, start;
    int t = tic - start;
    if (tic < TICRATE)
        return;
    if (tic == TICRATE || t == SECONDS(10))
    {
        release_keys();
        if (!next_map(&episode, &map))
        {
            fprintf(stderr, "maps: %d maps, %d frames (%d with a picture)\n", count, frames, colourful);
            CHECK(count >= (gamemode == commercial ? 32 : 36) && colourful > frames * 9 / 10);
            exit(0);
        }
        G_DeferedInitNew(sk_hard, episode, map);
        start = tic;
        count++;
        return;
    }
    if (t == 2)
        CHECK(gamestate == GS_LEVEL && gamemap == map && gameepisode == episode);
    if (t % 15 == 0)
        for (int k = 0; k < NUM_KEYS; k++)
        {
            int down = rand() % 3 == 0;
            if (down != held[k])
                pc_key(*keys[k], held[k] = down);
        }
}

// Soak: the ByteBoi's buttons as prboom-go's main.c turns them into Doom's keys, each down at 1 in odds every 8 tics.
// SELECT and MENU are retro-go's virtual keys for C+A and C+B: they replace those, as on the ByteBoi. OPTION opens
// retro-go's menu there (not Doom's automap, its key_map): left out.
static const struct { int odds; const int *keys[3]; } buttons[] = {
    {3, {&key_up}}, {4, {&key_down}}, {3, {&key_left}}, {3, {&key_right}},
    {3, {&key_fire, &key_enter}},                   // A
    {4, {&key_speed, &key_strafe, &key_backspace}}, // B
    {4, {&key_use}},                                // C (START)
    {25, {&key_weapontoggle}},                      // SELECT (C+A)
    {100, {&key_escape}},                           // MENU (C+B): Doom's menu
};
enum { BUTTON_A = 4, BUTTON_B, BUTTON_C, BUTTON_SELECT, BUTTON_MENU, NUM_BUTTONS };
static int soak_tics, soak_seed, soak_tic, maps_started, deaths, intermissions, menus;

static void soak_done(void) // atexit: at the end, or at Doom's own Quit; _exit on failure, exit() mustn't be called again
{
    fprintf(stderr, "soak: %d s, seed %d%s: %d maps started, %d deaths, %d intermissions, %d menus opened, "
            "%d frames (%d with a picture)\n", soak_tic / TICRATE, soak_seed, soak_tic < soak_tics ? ", quit by Doom" : "",
            maps_started, deaths, intermissions, menus, frames, colourful);
    FILE *f = fopen("soak.ms", "w");
    if (!f || fprintf(f, "%d\n", soak_tic * 1000 / TICRATE) < 0 || fclose(f) || frames < soak_tic * 9 / 10 ||
        colourful <= frames / 2)
    {
        fprintf(stderr, "FAILED: soak\n");
        _exit(1);
    }
}

static void press(int button, int down)
{
    for (int i = 0; i < 3 && buttons[button].keys[i]; i++)
        pc_key(*buttons[button].keys[i], down);
}

static void soak(int tic)
{
    static int down[NUM_BUTTONS], episode, map, prev_dead, prev_inter, prev_menu, menu_since;
    soak_tic = tic;
    if (tic == soak_tics)
        exit(0); // soak_done
    if (tic < TICRATE) // the title screen first, as in play()
        return;
    if ((tic - TICRATE) % SECONDS(120) == 0) // a random map and skill
    {
        for (int b = 0; b < NUM_BUTTONS; b++)
            if (down[b])
                press(b, down[b] = 0);
        int count = 0, e = 1, m = 0, pick;
        while (next_map(&e, &m))
            count++;
        pick = rand() % count, episode = 1, map = 0;
        for (int i = 0; i <= pick; i++)
            next_map(&episode, &map);
        G_DeferedInitNew(sk_baby + rand() % 5, episode, map);
        maps_started++;
        return;
    }
    const player_t *p = &players[consoleplayer];
    int dead = gamestate == GS_LEVEL && p->playerstate == PST_DEAD, inter = gamestate == GS_INTERMISSION;
    deaths += dead && !prev_dead, intermissions += inter && !prev_inter, menus += menuactive && !prev_menu;
    prev_dead = dead, prev_inter = inter;
    if (menuactive && !prev_menu)
        menu_since = tic;
    prev_menu = menuactive;
    if (menuactive && tic - menu_since >= SECONDS(10)) // Escape closes it from any depth (or answers its prompt)
    {
        pc_key(key_escape, 1);
        pc_key(key_escape, 0);
        menu_since = tic;
    }
    if (tic % 8)
        return;
    int next[NUM_BUTTONS];
    for (int b = 0; b < NUM_BUTTONS; b++)
        next[b] = rand() % buttons[b].odds == 0;
    if (next[BUTTON_SELECT])
        next[BUTTON_C] = next[BUTTON_A] = 0;
    if (next[BUTTON_MENU])
        next[BUTTON_C] = next[BUTTON_B] = 0;
    for (int b = 0; b < NUM_BUTTONS; b++)
        if (next[b] != down[b])
            press(b, down[b] = next[b]);
}

// The resume test's state, carried from resume-store to resume-load in a file
#define RESUME_STATE "resume-state.txt"
static struct { int x, y, angle, health, ammo, leveltime, map, episode; } state;

static void read_state(void)
{
    const player_t *p = &players[consoleplayer];
    state.x = p->mo->x, state.y = p->mo->y, state.angle = p->mo->angle, state.health = p->health;
    state.ammo = p->ammo[am_clip], state.leveltime = leveltime, state.map = gamemap, state.episode = gameepisode;
}

static void resume_store(int tic)
{
    if (tic == TICRATE) // after the title screen's start, as in play()
        G_DeferedInitNew(sk_hard, 1, 2); // MAP02 or E1M2
    if (tic > SECONDS(2) && tic < SECONDS(12) && tic % 15 == 0)
        for (int k = 0; k < NUM_KEYS; k++)
        {
            int down = rand() % 3 == 0;
            if (down != held[k])
                pc_key(*keys[k], held[k] = down);
        }
    if (tic == SECONDS(12))
        release_keys();
    if (tic < SECONDS(14))
        return;
    CHECK(gamestate == GS_LEVEL && players[consoleplayer].playerstate == PST_LIVE);
    read_state();
    G_SaveGameNow(99, "Resume");
    FILE *f = fopen(RESUME_STATE, "wb");
    CHECK(f && fwrite(&state, sizeof(state), 1, f) == 1 && fclose(f) == 0);
    fprintf(stderr, "resume-store: map %d, level time %d\n", state.map, state.leveltime);
    exit(0);
}

static void resume_load(int tic)
{
    // -loadgame loads in the first tic's G_Ticker, before any title screen; that tic then runs, nobody moving
    if (tic == 0)
    {
        CHECK(gameaction == ga_loadgame);
        return;
    }
    typeof(state) stored;
    FILE *f = fopen(RESUME_STATE, "rb");
    CHECK(f && fread(&stored, sizeof(stored), 1, f) == 1);
    fclose(f);
    read_state();
    CHECK(gamestate == GS_LEVEL && !demoplayback && usergame);
    stored.leveltime++;
    CHECK(!memcmp(&state, &stored, sizeof(state)));
    fprintf(stderr, "resume-load: map %d, level time %d: the stored game\n", state.map, state.leveltime);
    exit(0);
}

// Demo mode: counts the tics played; checked at exit (PrBoom exits by itself at the demo's end marker)
static const char *demo_name;
static int demo_tics;

static void demo(int tic)
{
    demo_tics += demoplayback;
    CHECK(tic < SECONDS(60 * 60));
}

static void demo_done(void) // atexit: _exit on failure, exit() mustn't be called again
{
    int lump = W_CheckNumForName(demo_name); // not W_GetNumForName: its I_Error would exit again, from atexit
    if (lump < 0)
        _exit(1); // PrBoom has reported it (I_Error)
    int length = W_LumpLength(lump), expected = -1;
    const byte *header = W_CacheLumpNum(lump);
    if (header[0] <= 109) // vanilla: 13-byte header, players 9-12, 4 bytes per player per tic, end marker
    {
        int players = header[9] + header[10] + header[11] + header[12];
        expected = players ? (length - 14) / (4 * players) : -1;
    }
    fprintf(stderr, "demo %s: %d tics played (%d in the lump), %d frames (%d with a picture)\n", demo_name, demo_tics,
            expected, frames, colourful);
    if (!demo_tics || (expected >= 0 && demo_tics != expected) || colourful <= frames * 9 / 10)
    {
        fprintf(stderr, "FAILED: demo %s\n", demo_name);
        _exit(1);
    }
}

int main(int argc, char **argv)
{
    if (argc == 4 && !strcmp(argv[2], "demo"))
    {
        pc_frame = frame;
        pc_tic = demo;
        demo_name = argv[3];
        atexit(demo_done);
        const char *args[] = {"-iwad", argv[1], "-playdemo", argv[3]};
        pc_run(4, args);
    }
    if (argc == 5 && !strcmp(argv[2], "soak"))
    {
        soak_tics = SECONDS(atoi(argv[3])), soak_seed = atoi(argv[4]);
        srand(soak_seed);
        fprintf(stderr, "soak: seed %d\n", soak_seed); // before anything fails: the seed repeats the run
        atexit(soak_done);
        pc_frame = frame;
        pc_tic = soak;
        const char *args[] = {"-iwad", argv[1], "-save", "."};
        pc_run(4, args);
    }
    if (argc != 3)
    {
        fprintf(stderr, "usage: %s <iwad> attract|play|maps|resume-store|resume-load|demo <lump>|soak <seconds> <seed>\n",
                argv[0]);
        return 2;
    }
    srand(1);
    pc_frame = frame;
    if (!strcmp(argv[2], "attract"))
        pc_tic = attract;
    else if (!strcmp(argv[2], "play"))
        pc_tic = play;
    else if (!strcmp(argv[2], "maps"))
        pc_tic = all_maps;
    else if (!strcmp(argv[2], "resume-store"))
        pc_tic = resume_store;
    else if (!strcmp(argv[2], "resume-load"))
        pc_tic = resume_load;
    else
        return 2;

    static const char *args[] = {"-iwad", NULL, "-save", ".", "-loadgame", "99"}; // as main.c's resume
    args[1] = argv[1];
    pc_run(pc_tic == resume_load ? 6 : 4, args);
}
