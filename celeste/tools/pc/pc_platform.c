// port.h on a PC, headless, for the smoke test: the game runs on a virtual clock (what it sleeps, plus 10 us a clock or
// button read so a busy wait ends), its buttons come from a script, its frames can go to PPM files. Sound is mixed as
// the clock passes, as the platform's audio thread would.
//   celeste-pc <data dir> <save dir> <script>
// The script: steps separated by spaces, timed on the virtual clock in frames of 1/30 s:
//   N            N frames, no button          N:KEYS   N frames holding KEYS (A, B, C, UP, DOWN, LEFT, RIGHT,
//   shot:NAME    writes the frame to NAME.ppm          SELECT, MENU, OPTION, joined by +; C is START)
//   random:N:SEED  N frames of the buttons at random, seeded (the soak): new ones every 10 frames
//   state:NAME   prints a STATE line named NAME: frames shown, the shown frame's CRC-32 (with its palette), audio
//                samples mixed that weren't 0, the clock in ms, the slow reads' time on the reader thread, the CRC-32
//                of the sound mixed
//   end          prints a STATE line and exits 0 (the game's own exit is exit 0 too, with a STATE line named exit)
//   power        a power-off: at the next frame (port_game_loop), prints a STATE line named power, stores the game to
//                resume (port/resume.c), prints "RESUME stored" or "RESUME none" and exits 0
//   slowsd:N     from here on each read of a file once the first frame is shown takes N ms: the reader thread
//                (port_audio_read) falls behind, elsewhere the game waits (the virtual clock moves on)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "port.h"

static uint8_t frame[PORT_WIDTH * PORT_HEIGHT], shown[PORT_WIDTH * PORT_HEIGHT], palette_rgb[256 * 3];
static int64_t clock_us;
static const char *data_dir, *save_dir;
static char *test_script, *step, *script_rest;
static int64_t step_end; // when the current step ends, on the virtual clock
static uint32_t step_keys;
static long frames_shown;
static int audio_rate;
static long audio_frames, audio_nonzero;
static bool ended, power_due;
static uint32_t sound_crc;
static int slow_ms;   // slowsd:
static bool in_mix;   // port_audio_mix runs (the sound thread)
static bool in_read;  // port_audio_read runs (the reader thread)
static long late_ms; // the reader thread's reads under slowsd:
static int64_t reader_free_us; // the reader thread is busy (a slow read) until then
static uint32_t random_state; // random:'s generator (xorshift32), 0 when not in a random step
static int64_t random_next_us;
#define FRAME_US (1000000 / 30)

uint8_t *port_framebuffer(void) { return frame; }
void port_set_palette(const uint8_t *rgb) { memcpy(palette_rgb, rgb, sizeof(palette_rgb)); }
static int64_t audio_mixed_us; // the clock up to which sound is mixed
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, size_t n);

static void advance(int64_t us)
{
    clock_us += us;
    while (audio_rate && audio_mixed_us + 10000 <= clock_us) // 10 ms buffers
    {
        static int16_t buf[2 * PORT_AUDIO_RATE / 100 + 2];
        int n = audio_rate / 100;
        // The reader thread first, as far as its time allows: it fills the ring until there's nothing to do
        while (reader_free_us <= audio_mixed_us)
        {
            in_read = true;
            bool more = port_audio_read();
            in_read = false;
            if (!more)
                break;
        }
        in_mix = true;
        port_audio_mix(buf, n);
        in_mix = false;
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

// The shown frame as it looks: each pixel's colour
static uint32_t screen_crc(void)
{
    uint32_t crc = 0;
    for (int i = 0; i < PORT_WIDTH * PORT_HEIGHT; i++)
        crc = crc32_update(crc, &palette_rgb[shown[i] * 3], 3);
    return crc;
}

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
        fwrite(&palette_rgb[shown[i] * 3], 3, 1, f);
    fclose(f);
}

static void print_state(const char *name)
{
    fprintf(stderr, "STATE %s frame=%ld screen=%08x audio=%ld/%ld clock=%lld late=%ld sound=%08x\n", name,
            frames_shown, (unsigned)screen_crc(), audio_nonzero, audio_frames, (long long)(clock_us / 1000), late_ms,
            (unsigned)sound_crc);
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
            step_keys = 0;
            step_end = INT64_MAX;
            return;
        }
        else if (!strncmp(step, "slowsd:", 7))
            slow_ms = atoi(step + 7);
        else if (!strncmp(step, "music:", 6)) // music:<index>:<fade ms>, as the game's music() (-1: a fade out)
        {
            const char *fade = strchr(step + 6, ':');
            audio_music(atoi(step + 6), fade ? atoi(fade + 1) : 0);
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
    fprintf(stderr, "RESUME %s\n", port_game_in_progress() && port_resume_store() ? "stored" : "none");
    ended = true;
    exit(0);
}

const char *port_build_id(void) { return "pc"; }

// fread under slowsd: (linked with --wrap=fread). A read on the sound thread under the audio lock would hold the game
// up on the device (its next sound call waits): refused.
size_t __real_fread(void *ptr, size_t size, size_t n, FILE *f);
size_t __wrap_fread(void *ptr, size_t size, size_t n, FILE *f)
{
    if (in_mix) // the sound thread must never wait for the card: the output would run dry (it repeats on the device)
    {
        fprintf(stderr, "a file read on the sound thread\n");
        abort();
    }
    if (slow_ms && frames_shown)
    {
        if (in_read)
        {
            late_ms += slow_ms;
            reader_free_us = (reader_free_us > audio_mixed_us ? reader_free_us : audio_mixed_us) + slow_ms * 1000LL;
        }
        else
            clock_us += (int64_t)slow_ms * 1000; // the game waits: no mixing from inside a read
    }
    return __real_fread(ptr, size, n, f);
}

// time() on the virtual clock from 2000-01-01 (linked with --wrap=time): runs repeat (the game seeds its random
// numbers with it)
time_t __wrap_time(time_t *t)
{
    time_t now = 946684800 + (time_t)(clock_us / 1000000);
    if (t)
        *t = now;
    return now;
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
    char *cc_argv[] = {"celeste", (char *)data_dir, (char *)save_dir, NULL};
    return celeste_main(3, cc_argv);
}
