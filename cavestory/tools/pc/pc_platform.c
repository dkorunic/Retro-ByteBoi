// port.h on a PC, headless, for the smoke test: the game runs on a virtual clock (what it sleeps, plus 10 us a clock or
// button read so a busy wait ends), its buttons come from a script, its frames can go to PPM files. Sound is mixed as
// the clock passes, as the platform's audio thread would.
//   cavestory-pc <data dir> <save dir> <script>
// The script: steps separated by spaces, timed on the virtual clock in ticks of 1/50 s (the game's):
//   N            N frames, no button          N:KEYS   N frames holding KEYS (A, B, C, UP, DOWN, LEFT, RIGHT,
//   shot:NAME    writes the frame to NAME.ppm          SELECT, MENU, OPTION, joined by +; C is START)
//   random:N:SEED  N ticks of the buttons at random, seeded (the soak): new ones every 10 ticks; every 2 minutes of
//                play another stage (port_switch_stage at tile 16, 16, as the console's warp)
//   state:NAME   prints a STATE line named NAME: frames shown, the shown frame's CRC-32, audio samples mixed that
//                weren't 0, the clock in ms, the CRC-32 of the sound mixed, the bytes allocated, the longest mixer
//                call so far (mix=, us of CPU), and the game (port_where: the mode, stage=-1 out of play)
//   stage:N:X:Y  leaves the stage for stage N, the player at tile X, Y (port_switch_stage: in play only)
//   console:CMD  runs CMD (_ for a space) in NXEngine's debug console (port_console): console:giveweapon_2
//   end          prints a STATE line and exits 0 (the game's own exit is exit 0 too, with a STATE line named exit)
//   power        a power-off: at the next frame (port_game_loop) in a game in progress, else at once, prints a STATE
//                line named power, stores the game to resume (port/resume.cpp), prints "RESUME stored" or "RESUME
//                none" and exits 0
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "port.h"
#ifdef __SANITIZE_ADDRESS__
size_t __sanitizer_get_current_allocated_bytes(void); // ASan's, every allocation (new too): its header isn't installed
#else
#include <malloc.h>
#endif

static uint16_t frame[PORT_WIDTH * PORT_HEIGHT], shown[PORT_WIDTH * PORT_HEIGHT]; // RGB565, big-endian
static int64_t clock_us;
static const char *data_dir, *save_dir;
static char *test_script, *step, *script_rest;
static int64_t step_end; // when the current step ends, on the virtual clock
static uint32_t step_keys;
static long frames_shown;
static int audio_rate;
static long audio_frames, audio_nonzero;
static bool ended, power_due;
static int64_t power_at; // when the power step came: games/common waits 15 s for a frame to store from
static uint32_t sound_crc;
static uint32_t random_state; // random:'s generator (xorshift32), 0 when not in a random step
static int64_t random_next_us, random_hop_us;
#define HOP_US (120 * 1000000LL) // random: a stage of the game's every 2 min of play (Doom's soak: a map)
#define FRAME_US (1000000 / 50) // a tick

uint8_t *port_framebuffer(void) { return (uint8_t *)frame; }
static int64_t audio_mixed_us; // the clock up to which sound is mixed
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, size_t n);

// The longest a mixer call took, in this thread's CPU time: the device's sound task has the I2S output's ~32 ms of
// queued buffers to mix the next in, the game waits on its lock meanwhile (a PC is some 50 times faster)
static long mix_max_us;

static void advance(int64_t us)
{
    clock_us += us;
    while (audio_rate && audio_mixed_us + 10000 <= clock_us) // 10 ms buffers
    {
        static int16_t buf[2 * PORT_AUDIO_RATE / 100 + 2];
        int n = audio_rate / 100;
        while (port_audio_read()) // the device's reader task, ahead of the mixer: Organya's due beats
            ;
        struct timespec t0, t1;
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t0);
        port_audio_mix(buf, n);
        clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t1);
        long us = (long)(t1.tv_sec - t0.tv_sec) * 1000000 + (t1.tv_nsec - t0.tv_nsec) / 1000;
        if (us > mix_max_us)
            mix_max_us = us;
        for (int i = 0; i < 2 * n; i++)
            audio_nonzero += buf[i] != 0;
        sound_crc = crc32_update(sound_crc, (const uint8_t *)buf, 2 * n * sizeof(*buf));
        audio_frames += n;
        audio_mixed_us += 10000;
    }
}

int64_t port_time_us(void)
{
    advance(10);
    return clock_us;
}
void port_sleep_us(int us) { advance(us > 0 ? us : 0); }
// Counted, not taken (one thread): a lock left held deadlocks the device's mixer, one released twice breaks its mutex
static int audio_lock_depth;
// The output started and stopped under the audio lock (port.h): on the device the mixer may be in the game's callback
static void check_audio_locked(const char *what)
{
    if (!audio_lock_depth)
    {
        fprintf(stderr, "%s outside the audio lock\n", what);
        abort();
    }
}
void port_audio_start(int sample_rate)
{
    check_audio_locked("port_audio_start");
    audio_rate = sample_rate;
    audio_mixed_us = clock_us;
}
void port_audio_stop(void)
{
    check_audio_locked("port_audio_stop");
    audio_rate = 0;
}
void port_audio_lock(void) { audio_lock_depth++; }
void port_audio_unlock(void)
{
    if (--audio_lock_depth < 0)
    {
        fprintf(stderr, "audio lock released more often than taken\n");
        abort();
    }
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, size_t n)
{
    crc = ~crc;
    while (n--)
    {
        crc ^= *p++;
        for (int k = 0; k < 8; k++)
            crc = crc >> 1 ^ (0xEDB88320u & -(crc & 1));
    }
    return ~crc;
}

static uint32_t screen_crc(void) { return crc32_update(0, (const uint8_t *)shown, sizeof(shown)); }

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
    {
        const uint8_t *p = (const uint8_t *)&shown[i]; // big-endian RGB565
        uint16_t v = (uint16_t)(p[0] << 8 | p[1]);
        uint8_t rgb[3] = {(uint8_t)((v >> 8 & 0xf8) | v >> 13), (uint8_t)((v >> 3 & 0xfc) | (v >> 9 & 3)),
                          (uint8_t)((v << 3 & 0xf8) | (v >> 2 & 7))};
        fwrite(rgb, 3, 1, f);
    }
    fclose(f);
}

static long heap_bytes(void)
{
#ifdef __SANITIZE_ADDRESS__
    return (long)__sanitizer_get_current_allocated_bytes();
#else
    return (long)mallinfo2().uordblks;
#endif
}

static void print_state(const char *name)
{
    char where[160];
    port_where(where, sizeof(where));
    fprintf(stderr, "STATE %s frame=%ld screen=%08x audio=%ld/%ld clock=%lld sound=%08x heap=%ld mix=%ld %s\n", name,
            frames_shown, (unsigned)screen_crc(), audio_nonzero, audio_frames, (long long)(clock_us / 1000),
            (unsigned)sound_crc, heap_bytes(), mix_max_us, where);
}

static void exit_state(void)
{
    if (!ended)
        print_state("exit");
    ended = true;
}

// random:'s buttons, each down at 1 in odds. SELECT and MENU are retro-go's virtual keys for C+A and C+B: they
// replace those, as on the ByteBoi. OPTION opens retro-go's menu there, the game never sees it: left out.
static uint32_t random_keys(void)
{
    static const struct { uint32_t key; int odds; } odds[] = {
        {PORT_KEY_UP, 3}, {PORT_KEY_DOWN, 3}, {PORT_KEY_LEFT, 3}, {PORT_KEY_RIGHT, 3}, {PORT_KEY_A, 2},
        {PORT_KEY_B, 4}, {PORT_KEY_START, 4}, {PORT_KEY_SELECT, 25}, {PORT_KEY_MENU, 40},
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
        else if (!strcmp(step, "end"))
        {
            print_state("end");
            ended = true;
            exit(0);
        }
        else if (!strcmp(step, "power")) // no button from here on: the next frame powers off
        {
            power_due = true;
            power_at = clock_us;
            step_keys = 0;
            step_end = INT64_MAX;
            return;
        }
        else if (!strncmp(step, "stage:", 6))
        {
            int n = 0, x = 0, y = 0;
            sscanf(step + 6, "%d:%d:%d", &n, &x, &y);
            port_switch_stage(n, x, y);
        }
        else if (!strncmp(step, "console:", 8))
        {
            char command[64];
            snprintf(command, sizeof(command), "%s", step + 8);
            for (char *c = command; *c; c++)
                if (*c == '_')
                    *c = ' ';
            port_console(command);
        }
        else if (!strncmp(step, "random:", 7))
        {
            int frames = atoi(step + 7);
            const char *seed = strchr(step + 7, ':');
            random_state = (seed ? (uint32_t)strtoul(seed + 1, NULL, 10) : 1) * 2654435761u; // seeds n, n+1 apart
            random_state += !random_state; // never 0: xorshift's fixed point
            random_next_us = clock_us, random_hop_us = clock_us + HOP_US;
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

static void power_off(bool store)
{
    print_state("power");
    fprintf(stderr, "RESUME %s\n", store && port_resume_store() ? "stored" : "none");
    ended = true;
    exit(0);
}

uint32_t port_buttons(void)
{
    advance(10);
    run_script();
    for (; random_state && random_next_us <= clock_us; random_next_us += 10 * FRAME_US)
        step_keys = random_keys();
    if (random_state && clock_us >= random_hop_us && port_game_in_progress())
    {
        // The game's stages but Null (0), the intro's (72) and the credits' (74-78, 89, 93); warp's tile (16, 16)
        static const uint8_t skip[] = {0, 72, 74, 75, 76, 77, 78, 89, 93};
        int stage;
        do
        {
            random_state ^= random_state << 13, random_state ^= random_state >> 17, random_state ^= random_state << 5;
            stage = random_state % 95;
        } while (memchr(skip, stage, sizeof(skip)));
        port_switch_stage(stage, 16, 16);
        random_hop_us = clock_us + HOP_US;
    }
    // As the device's power_tick: nothing to store, off at once; no frame to store from in 15 s, off without
    if (power_due && (!port_game_in_progress() || clock_us - power_at > 15000000))
        power_off(false);
    // As games/common's: OPTION, and MENU held 500 ms, open retro-go's menus (closed at once here), which take the
    // keys: the game reads none that time
    static int64_t menu_since;
    if (step_keys & PORT_KEY_OPTION)
    {
        port_skip_time();
        return 0;
    }
    if (!(step_keys & PORT_KEY_MENU))
        menu_since = 0;
    else if (!menu_since)
        menu_since = clock_us;
    else if (clock_us - menu_since >= 500000)
    {
        port_skip_time();
        menu_since = 0;
        return 0;
    }
    return step_keys;
}

void port_game_loop(void)
{
    if (power_due)
        power_off(port_game_in_progress());
}

const char *port_build_id(void) { return "pc"; }

// time() on the virtual clock from 2000-01-01 (linked with --wrap=time): runs repeat (the game seeds its random
// numbers with it)
time_t __wrap_time(time_t *t)
{
    time_t now = 946684800 + (time_t)(clock_us / 1000000);
    if (t)
        *t = now;
    return now;
}

// fopen() as the ByteBoi's FatFs takes paths (linked with --wrap=fopen): it has no "." or ".." entries, where Linux
// resolves them (sprites.sif's "../endpic/pixel.bmp" crashed the device's title, esp-emu)
FILE *__real_fopen(const char *path, const char *mode);
FILE *__wrap_fopen(const char *path, const char *mode)
{
    for (const char *p = path; *p; p = strchr(p, '/') ? strchr(p, '/') + 1 : p + strlen(p))
        if ((p[0] == '.' && (p[1] == '/' || !p[1])) || (p[0] == '.' && p[1] == '.' && (p[2] == '/' || !p[2])))
        {
            fprintf(stderr, "fopen: \"%s\": FatFs has no . or .. entries\n", path);
            abort();
        }
    return __real_fopen(path, mode);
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
    advance(10);
    run_script();
}

int main(int argc, char **argv)
{
    if (argc != 4)
    {
        fprintf(stderr, "usage: %s <data dir> <save dir> <script>\n", argv[0]);
        return 2;
    }
    data_dir = argv[1];
    save_dir = argv[2];
    test_script = strdup(argv[3]);
    setvbuf(stdout, NULL, _IONBF, 0);
    atexit(exit_state);
    return cavestory_main(data_dir, save_dir);
}
