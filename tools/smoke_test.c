// Runs PrBoom (the firmware's patched sources, tools/pc_platform.c) under ASan/UBSan; built and run by smoke_test.sh.
//   smoke_test <iwad> attract   the title screens and demos, as when the ByteBoi is left alone: every demo, to its end
//   smoke_test <iwad> play      4 maps at the hardest skill with random input; on each, a savegame stored at the
//                               start and loaded back later must bring back the same player and level time
//   smoke_test <iwad> resume-store, then resume-load: the firmware's resume (patch 11): random play, a save at
//                               once (G_SaveGameNow, patch 10) to slot 99, then a fresh start with -loadgame 99, as
//                               the next boot does, must be in that game: the same player and level time
// Fails on any sanitizer report, engine error (I_Error) or check below.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <doomstat.h>
#include <d_event.h>
#include <g_game.h>
#include <p_mobj.h>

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
static int map_index = -1, map_start, saved_count, loaded_count, moved_count;
#define MAP_TICS SECONDS(45)
#define SAVE_AT SECONDS(4)   // standing still since the map started: monsters still asleep
#define LOAD_AT SECONDS(40)  // after random play, keys released a second before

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

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        fprintf(stderr, "usage: %s <iwad> attract|play|resume-store|resume-load\n", argv[0]);
        return 2;
    }
    srand(1);
    pc_frame = frame;
    if (!strcmp(argv[2], "attract"))
        pc_tic = attract;
    else if (!strcmp(argv[2], "play"))
        pc_tic = play;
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
