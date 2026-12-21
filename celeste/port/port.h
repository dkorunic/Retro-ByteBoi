// What the platform glue in port/ needs from the platform under it: games/common (byteboi_game.h) on the ByteBoi,
// tools/pc/pc_platform.c on a PC (the smoke test). ccleste's PICO-8 calls are served by port/platform.c (the frame,
// the buttons, the main loop) and port/audio.c (sound effects and music).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// The buttons, as retro-go's RG_KEY_*: the ByteBoi's seven keys and retro-go's virtual keys for its combinations
// (SELECT = C+A, MENU = C+B, OPTION = C+Up). START is C.
enum {
    PORT_KEY_UP = 1 << 0, PORT_KEY_RIGHT = 1 << 1, PORT_KEY_DOWN = 1 << 2, PORT_KEY_LEFT = 1 << 3,
    PORT_KEY_SELECT = 1 << 4, PORT_KEY_START = 1 << 5, PORT_KEY_MENU = 1 << 6, PORT_KEY_OPTION = 1 << 7,
    PORT_KEY_A = 1 << 8, PORT_KEY_B = 1 << 9,
};

#define PORT_WIDTH 128  // PICO-8's screen; retro-go scales it to the panel
#define PORT_HEIGHT 128
#define PORT_AUDIO_RATE 22050 // the data's (snd*.wav, mus*.pcm): over the DAC's minimum, sent as it is

// The 8-bit indexed frame (PORT_WIDTH x PORT_HEIGHT, no padding), shown by port_present()
uint8_t *port_framebuffer(void);
void port_present(void);
// 256 colours, R, G, B each 0-255
void port_set_palette(const uint8_t *rgb);
// The buttons held now (PORT_KEY_*). The platform may block in here (retro-go's menus).
uint32_t port_buttons(void);
// A monotonic clock
int64_t port_time_us(void);
void port_sleep_us(int us);

// Called once a game frame, where the game's state is whole: a due power-off saves and goes from here
void port_game_loop(void);

// saves.c, files that survive a power cut: written to <name>.tmp (create), put in place whole (commit: closes it;
// false if anything failed or the writer says it isn't whole, the old file then left as it was); recover before
// reading <name>.
FILE *port_save_create(const char *name);
bool port_save_commit(FILE *f, const char *name, bool whole);
void port_save_recover(const char *name);

// Provided by port/ for the platform: after blocking for a while (its own menus), so the game doesn't catch up on
// the time it missed
void port_skip_time(void);

// The game: argv[1] the data directory (gfx.bmp, font.bmp, snd*.wav, mus*.pcm), argv[2] the save directory
int celeste_main(int argc, char **argv);

// audio.c, for platform.c: the data read at start (missing files logged, the game goes on without them), PICO-8's
// sfx() and music(), the pause
void audio_load(const char *data_dir);
void audio_sfx(int id);
void audio_music(int index, int fade_ms);
void audio_pause(bool paused);
int audio_music_now(void); // the music asked for last: its index, -1 for none

// platform.c, for resume.c: the camera, read (set false) or set
void platform_camera(int32_t *x, int32_t *y, bool set);

// resume.c: a game in progress kept across a power-off. A power-off stores it (port_resume_store, from
// port_game_loop, when port_game_in_progress), the next start loads it, once (resume_take, after Celeste_P8_init:
// true with its frame in port_framebuffer). port_build_id (the platform's) tells another build's file.
bool port_game_in_progress(void);
bool port_resume_store(void);
bool resume_take(const char *save_dir);
const char *port_build_id(void);

// Sound: the platform starts its output at PORT_AUDIO_RATE, then calls port_audio_mix() (port/audio.c) for each
// buffer, from its own thread; port_audio_lock (recursive) guards the voices. port_audio_start/stop are called under
// it. The music is read from the card by port_audio_read, which the platform calls from a thread of its own (again
// at once while it returns true, else after a while), into a ring port_audio_mix takes from: a slow card leaves the
// music out for a while, never holds up the game or the sound thread.
void port_audio_start(int sample_rate);
void port_audio_stop(void);
void port_audio_lock(void);
void port_audio_unlock(void);
void port_audio_mix(int16_t *stereo, int frames); // interleaved left/right
bool port_audio_read(void);
