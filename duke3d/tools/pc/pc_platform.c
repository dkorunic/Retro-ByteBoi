// port.h on a PC, headless, for the smoke test: the game runs on a virtual clock (1/30 s a frame, plus what it
// sleeps, plus 10 us a clock or button read so a busy wait ends), its buttons come from a script, its frames go to
// PPM files. Sound is mixed as the clock passes, as the platform's audio thread would.
//   duke3d-pc <data dir> <script>
// The script: steps separated by spaces, timed on the virtual clock in frames of 1/30 s (the game may wait for a
// key's release without showing a frame):
//   N            N frames, no button          N:KEYS   N frames holding KEYS (A, B, C, UP, DOWN, LEFT, RIGHT,
//   shot:NAME    writes the frame to NAME.ppm          SELECT, MENU, OPTION, joined by +; C is START)
//   random:N:SEED  N frames of the buttons at random, seeded (the soak): new ones every 10 frames
//   state:NAME   prints a STATE line named NAME (mode, level, position, health, ammo, sound mixed, the clock in ms)
//   end          prints a STATE line and exits 0 (the game's own exit is exit 0 too, with a STATE line named exit)
//   record:FILE  from here on appends the screen to FILE at 20 FPS on the virtual clock (make_demo.sh): 320x240
//                palette indexes, the frame centred as retro-go's default scaling shows it, then the palette (256
//                x RGB, through the display's RGB565)
//   power        a power-off: at the game's main loop, prints a STATE line named power, stores the game to resume
//                (port/resume.c), prints "RESUME stored" or "RESUME none" and exits 0
// A start with a stored game loads it, as on the ByteBoi, and prints "RESUME loading" ("RESUME loading, record
// left" if the record wasn't removed: it would resume again).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "duke3d.h"
#include "port.h"

int duke_main(int argc, char **argv);
void CONFIG_WriteSetup(void); // the game's (Game/src/config.c)

static uint8_t frame[PORT_WIDTH * PORT_HEIGHT], shown[PORT_WIDTH * PORT_HEIGHT], palette_rgb[256 * 3];
static int64_t clock_us;
static const char *data_dir;
static char *test_script, *step, *script_rest; // strtok_r's: the game's console uses strtok
static int64_t step_end; // when the current step ends, on the virtual clock
static uint32_t step_keys;
static long frames_shown;
static int audio_rate;
static long audio_frames, audio_nonzero;
static bool power_due, ended;
static uint32_t random_state; // random:'s generator (xorshift32), 0 when not in a random step
static int64_t random_next_us;
static FILE *rec_out;
static int64_t rec_next_us;
#define SCREEN_HEIGHT 240

// The screen now: the last frame shown, in the palette of the moment (the device resends it on a change)
static void record_frame(void)
{
    static uint8_t screen[PORT_WIDTH * SCREEN_HEIGHT], rgb[256 * 3];
    int black = 0, best = INT32_MAX, top = (SCREEN_HEIGHT - PORT_HEIGHT) / 2;
    for (int i = 0; i < 256; i++)
    {
        const uint8_t *c = &palette_rgb[i * 3];
        rgb[i * 3] = (c[0] >> 3) * 255 / 31; // RGB565, as the display is sent
        rgb[i * 3 + 1] = (c[1] >> 2) * 255 / 63;
        rgb[i * 3 + 2] = (c[2] >> 3) * 255 / 31;
        if (c[0] + c[1] + c[2] < best)
            best = c[0] + c[1] + c[2], black = i;
    }
    memset(screen, black, sizeof(screen));
    memcpy(screen + top * PORT_WIDTH, shown, sizeof(shown));
    if (fwrite(screen, sizeof(screen), 1, rec_out) != 1 || fwrite(rgb, sizeof(rgb), 1, rec_out) != 1)
    {
        perror("record");
        exit(2);
    }
}

uint8_t *port_framebuffer(void) { return frame; }
void port_set_palette(const uint8_t *rgb) { memcpy(palette_rgb, rgb, sizeof(palette_rgb)); }
static int64_t audio_mixed_us; // the clock up to which sound is mixed

static void advance(int64_t us)
{
    clock_us += us;
    for (; rec_out && rec_next_us <= clock_us; rec_next_us += 1000000 / 20)
        record_frame();
    while (audio_rate && audio_mixed_us + 10000 <= clock_us) // 10 ms buffers; the mixer runs under the sanitizers
    {
        static int16_t buf[2 * 48000 / 100];
        int n = audio_rate / 100;
        port_audio_mix(buf, n);
        for (int i = 0; i < 2 * n; i++)
            audio_nonzero += buf[i] != 0;
        audio_frames += n;
        audio_mixed_us += 10000;
    }
}

int64_t port_time_us(void)
{
    advance(10);
    return clock_us;
}

void port_sleep_us(int us) { advance(us); }
const char *port_data_dir(void) { return data_dir; }
const char *port_grp_file(void) { return NULL; } // the game's own search: DUKE3D.GRP in the data directory
void port_audio_start(int sample_rate)
{
    audio_rate = sample_rate;
    audio_mixed_us = clock_us;
}
void port_audio_stop(void) { audio_rate = 0; }
// Counted, not taken (one thread): a lock left held deadlocks the device's mixer, one released twice breaks its mutex
static int audio_lock_depth;
void port_audio_lock(void) { audio_lock_depth++; }
void port_audio_unlock(void)
{
    if (--audio_lock_depth < 0)
    {
        fprintf(stderr, "audio lock released more often than taken\n");
        abort();
    }
}
void port_music_lock(void) {}
void port_music_unlock(void) {}
#define FRAME_US (1000000 / 30)

static void shot(const char *name)
{
    char path[256];
    snprintf(path, sizeof(path), "%s.ppm", name);
    FILE *f = fopen(path, "wb");
    if (!f)
    {
        perror(path);
        exit(2);
    }
    fprintf(f, "P6\n%d %d\n255\n", PORT_WIDTH, PORT_HEIGHT);
    for (int i = 0; i < PORT_WIDTH * PORT_HEIGHT; i++)
        fwrite(&palette_rgb[frame[i] * 3], 3, 1, f);
    fclose(f);
}

static void print_state(const char *name)
{
    struct player_struct *p = &ps[myconnectindex];
    fprintf(stderr, "STATE %s frame=%ld gm=%d volume=%d level=%d x=%d y=%d z=%d ang=%d health=%d ammo=%d audio=%ld/%ld music=%ld clock=%lld\n",
            name, frames_shown, p->gm, ud.volume_number, ud.level_number, (int)p->posx, (int)p->posy, (int)p->posz,
            (int)p->ang, sprite[p->i].extra, p->ammo_amount[p->curr_weapon], audio_nonzero, audio_frames,
            port_music_nonzero(), (long long)(clock_us / 1000));
}

// The game's own exit (its Quit, or Error): a STATE line named exit
static void exit_state(void)
{
    if (!ended)
        print_state("exit");
    ended = true; // once: the game's exit may run the handlers again
}

// random:'s buttons, each down at 1 in odds. SELECT and MENU are retro-go's virtual keys for C+A and C+B: they
// replace those, as on the ByteBoi. OPTION opens retro-go's menu there, the game never sees it: left out.
static uint32_t random_keys(void)
{
    static const struct { uint32_t key; int odds; } odds[] = {
        {PORT_KEY_UP, 3}, {PORT_KEY_DOWN, 4}, {PORT_KEY_LEFT, 3}, {PORT_KEY_RIGHT, 3}, {PORT_KEY_A, 3},
        {PORT_KEY_B, 4}, {PORT_KEY_START, 4}, {PORT_KEY_SELECT, 25}, {PORT_KEY_MENU, 60},
    };
    uint32_t keys = 0;
    for (size_t i = 0; i < sizeof(odds) / sizeof(*odds); i++)
    {
        random_state ^= random_state << 13, random_state ^= random_state >> 17, random_state ^= random_state << 5;
        if (random_state % odds[i].odds == 0)
            keys |= odds[i].key;
    }
    if (keys & PORT_KEY_SELECT)
        keys &= ~(PORT_KEY_START | PORT_KEY_A);
    if (keys & PORT_KEY_MENU)
        keys &= ~(PORT_KEY_START | PORT_KEY_B);
    return keys;
}

static uint32_t parse_keys(const char *s)
{
    static const struct { const char *name; uint32_t key; } names[] = {
        {"UP", PORT_KEY_UP}, {"DOWN", PORT_KEY_DOWN}, {"LEFT", PORT_KEY_LEFT}, {"RIGHT", PORT_KEY_RIGHT},
        {"A", PORT_KEY_A}, {"B", PORT_KEY_B}, {"C", PORT_KEY_START}, {"SELECT", PORT_KEY_SELECT},
        {"MENU", PORT_KEY_MENU}, {"OPTION", PORT_KEY_OPTION},
    };
    uint32_t keys = 0;
    while (*s)
    {
        size_t len = strcspn(s, "+");
        size_t i = 0;
        while (i < sizeof(names) / sizeof(*names) && !(strlen(names[i].name) == len && !strncmp(names[i].name, s, len)))
            i++;
        if (i == sizeof(names) / sizeof(*names))
        {
            fprintf(stderr, "unknown key in script: %.*s\n", (int)len, s);
            exit(2);
        }
        keys |= names[i].key;
        s += len + (s[len] == '+');
    }
    return keys;
}

// The next step of the script that takes frames; the others (shot, state, end) run on the way
static void next_step(void)
{
    random_state = 0;
    while ((step = strtok_r(step ? NULL : test_script, " ", &script_rest)))
    {
        if (!strncmp(step, "shot:", 5))
            shot(step + 5);
        else if (!strncmp(step, "state:", 6))
            print_state(step + 6);
        else if (!strcmp(step, "power")) // no button from here on: the main loop exits
        {
            power_due = true;
            step_keys = 0;
            step_end = INT64_MAX;
            return;
        }
        else if (!strncmp(step, "record:", 7))
        {
            if (!(rec_out = fopen(step + 7, "wb")))
            {
                perror(step + 7);
                exit(2);
            }
            rec_next_us = clock_us;
        }
        else if (!strcmp(step, "end"))
        {
            if (rec_out && fclose(rec_out))
                exit(2);
            print_state("end");
            ended = true;
            exit(0);
        }
        else if (!strncmp(step, "random:", 7))
        {
            int frames = atoi(step + 7);
            const char *seed = strchr(step + 7, ':');
            random_state = (seed ? (uint32_t)strtoul(seed + 1, NULL, 10) : 1) * 2654435761u; // seeds n, n+1 apart
            random_state += !random_state; // never 0: xorshift's fixed point
            random_next_us = clock_us;
            step_end = clock_us + (int64_t)frames * FRAME_US;
            if (frames > 0)
                return;
        }
        else
        {
            char *colon = strchr(step, ':');
            int frames = atoi(step);
            step_keys = colon ? parse_keys(colon + 1) : 0;
            step_end = clock_us + (int64_t)frames * FRAME_US;
            if (frames > 0)
                return;
        }
    }
    fprintf(stderr, "script ended without \"end\"\n");
    exit(2);
}

static void run_script(void)
{
    while (clock_us >= step_end)
        next_step();
}

uint32_t port_buttons(void)
{
    advance(10);
    run_script();
    for (; random_state && random_next_us <= clock_us; random_next_us += 10 * FRAME_US)
        step_keys = random_keys();
    return step_keys;
}

void port_game_loop(void)
{
    if (!power_due)
        return;
    print_state("power");
    fprintf(stderr, "RESUME %s\n", port_resume_store() ? "stored" : "none");
    ended = true;
    exit(0);
}

void port_present(void)
{
    if (audio_lock_depth)
    {
        fprintf(stderr, "audio lock held across a frame\n");
        abort();
    }
    frames_shown++;
    memcpy(shown, frame, sizeof(shown));
    advance(FRAME_US);
    run_script();
}

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        fprintf(stderr, "usage: %s <data dir> <script>\n", argv[0]);
        return 2;
    }
    data_dir = argv[1];
    test_script = strdup(argv[2]);
    setvbuf(stdout, NULL, _IONBF, 0);
    atexit(CONFIG_WriteSetup); // main.c's RG_EVENT_SHUTDOWN, after every exit: after the game's own quit too
    atexit(exit_state);
    static char *duke_argv[] = {"duke3d", "/10", NULL}; // /10: the resume save (patch 11)
    bool resume = port_resume_take();
    if (resume)
        fprintf(stderr, "RESUME loading%s\n", access("resume.txt", F_OK) == 0 ? ", record left" : "");
    return duke_main(resume ? 2 : 1, duke_argv);
}
