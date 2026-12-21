// What the platform glue in port/ needs from the platform under it: games/common (byteboi_game.h) on the ByteBoi,
// tools/pc/pc_platform.c on a PC (the smoke test). Wolf4SDL's SDL3 calls are served by port/sdl.c and port/input.c,
// its OPL3 by port/opl3.c (dbopl).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

// The buttons, as retro-go's RG_KEY_*: the ByteBoi's seven keys and retro-go's virtual keys for its combinations
// (SELECT = C+A, MENU = C+B, OPTION = C+Up). START is C.
enum {
    PORT_KEY_UP = 1 << 0, PORT_KEY_RIGHT = 1 << 1, PORT_KEY_DOWN = 1 << 2, PORT_KEY_LEFT = 1 << 3,
    PORT_KEY_SELECT = 1 << 4, PORT_KEY_START = 1 << 5, PORT_KEY_MENU = 1 << 6, PORT_KEY_OPTION = 1 << 7,
    PORT_KEY_A = 1 << 8, PORT_KEY_B = 1 << 9,
};

#define PORT_WIDTH 320 // the game's 320x200 (--res 320 200)
#define PORT_HEIGHT 200
#define PORT_AUDIO_RATE 22050 // --samplerate: over the DAC's minimum, sent as it is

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
// A power-off is due (auto-sleep, battery): waits for a key end early, so the game gets to a frame to store from
bool port_power_off_due(void);

// saves.c, files that survive a power cut: written to <name>.tmp (create), put in place whole (commit: closes it;
// false if anything failed or the writer says it isn't whole, the old file then left as it was); recover before
// reading <name>.
FILE *port_save_create(const char *name);
bool port_save_commit(FILE *f, const char *name, bool whole);
void port_save_recover(const char *name);

// Provided by port/ for the platform: after blocking for a while (its own menus), so the game doesn't catch up on
// the time it missed
void port_skip_time(void);

// The game: upstream's main (its options: --datadir, --game, --configdir, --res, --samplerate)
int wolf3d_main(int argc, char **argv);

// resume.cpp: a game in progress kept across a power-off. A power-off stores it (port_resume_store, from
// port_game_loop, when port_game_in_progress), the next start loads it, once. port_build_id (the platform's) tells
// another build's file. port_where: the player, for the PC's STATE lines.
bool port_game_in_progress(void);
bool port_resume_store(void);
bool port_game_start(void); // at DemoLoop's start (patch 04): true with a stored game loaded, for its GameLoop
extern bool port_between_levels; // the intermission up to the next level's play (patch 10): in progress, stored there
void port_complete_level(void); // the PC test's: ends the level played as its exit does (the intermission)
void port_write_config(void); // the settings, as upstream's Quit writes them (the platform's shutdown)
const char *port_build_id(void);
void port_where(char *text, size_t size);

// Sound: the platform starts its output at PORT_AUDIO_RATE, then calls port_audio_mix() (port/sdl.c: the game's
// stream callback) for each buffer, from its own thread; port_audio_lock (recursive) is the game's audio mutex.
// port_audio_start/stop are called under it.
void port_audio_start(int sample_rate);
void port_audio_stop(void);
void port_audio_lock(void);
void port_audio_unlock(void);
void port_audio_mix(int16_t *stereo, int frames); // interleaved left/right

#ifdef __cplusplus
}
#endif
