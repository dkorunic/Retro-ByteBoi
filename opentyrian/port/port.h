// What the platform glue in port/ needs from the platform under it: games/common (byteboi_game.h) on the ByteBoi,
// tools/pc/pc_platform.c on a PC (the smoke test). OpenTyrian's own SDL use is served by port/SDL.h and port/sdl.c.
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

#define PORT_WIDTH 320
#define PORT_HEIGHT 200
#define PORT_AUDIO_RATE 11025 // the game's mixer (Tyrian's own rate); the platform repeats frames for its output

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

// saves.c, files that survive a power cut (patch 02, file.c's userFileOpen and fileClose): written to <name>.tmp
// (create), put in place whole (commit: closes it; false if anything failed or the writer says it isn't whole, the
// old file then left as it was); recover before reading <name>.
FILE *port_save_create(const char *name);
bool port_save_commit(FILE *f, const char *name, bool whole);
void port_save_recover(const char *name);

// resume.c: a game in progress kept across a power-off. Where the game is (set in the game's code, patches 06, 08): in a
// level, at the Game Menu or between the two, a power-off stores it (port_resume_store, from port_game_loop), and the
// next start loads it, once (port_resume_take: the save slot, or 0)
enum { PORT_AT_TITLE, PORT_AT_MENU, PORT_IN_LEVEL, PORT_BETWEEN_LEVELS };
extern int port_where;
bool port_game_in_progress(void);
bool port_resume_store(void);
void port_menu_settle(void); // patch 06, game_menu.c: the shop's item list as left unbought
int port_resume_take(void);
void port_complete_level(void); // the PC test's: ends the level played as its end does

// Provided by port/ for the platform: after blocking for a while (its own menus), so the game doesn't catch up on
// the time it missed
void port_skip_time(void);

// Sound: the platform starts its output at PORT_AUDIO_RATE, then calls port_audio_mix() (port/sdl.c) for each buffer,
// from its own thread, under port_audio_lock (recursive; the game takes it around changes to the voices and music;
// port_audio_start/stop are called under it).
void port_audio_start(int sample_rate);
void port_audio_stop(void);
void port_audio_lock(void);
void port_audio_unlock(void);
void port_audio_mix(int16_t *stereo, int frames); // interleaved left/right
