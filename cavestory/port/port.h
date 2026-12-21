// What the platform glue in port/ needs from the platform under it: games/common (byteboi_game.h) on the ByteBoi,
// tools/pc/pc_platform.c on a PC (the smoke test). NXEngine's SDL 1.2 calls are served by port/sdl.c and
// port/input.c, its file opens by port/files.c.
#pragma once
#include <stdbool.h>
#include <stddef.h>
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

#define PORT_WIDTH 320 // the game's own 320x240, the whole screen
#define PORT_HEIGHT 240
#define PORT_AUDIO_RATE 22050 // NXEngine's: over the DAC's minimum, sent as it is

// The frame (PORT_WIDTH x PORT_HEIGHT 16-bit pixels, no padding), RGB565 big-endian as the display takes it (in
// memory: the high byte first), shown by port_present(). NXEngine draws straight into it (port/sdl.c: the video
// surface's pixels). Bytes, as games/common declares it for every port.
uint8_t *port_framebuffer(void);
void port_present(void);
// The buttons held now (PORT_KEY_*). The platform may block in here (retro-go's menus).
uint32_t port_buttons(void);
// A monotonic clock
int64_t port_time_us(void);
void port_sleep_us(int us);

// Called once a game tick, where the game's state is whole: a due power-off saves and goes from here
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

// The game (files.cpp): NXEngine's main with its relative paths under data_dir, its settings and profiles under
// save_dir. Returns as NXEngine's main does (0, or 1 on an error).
int cavestory_main(const char *data_dir, const char *save_dir);
// files.cpp: a relative path of the game's as the file it names (data or save directory); the buffer's or a static one
const char *port_path(const char *name);

// resume.cpp: a game in progress kept across a power-off. A power-off stores it (port_resume_store, from
// port_game_loop, when port_game_in_progress), the next start loads it, once. port_build_id (the platform's) tells
// another build's file.
bool port_game_in_progress(void);
bool port_resume_store(void);
// At the game's start (patch 07): take a stored game (read, removed, checked; true if there is one), then load it
// in a save's place (port_resume_load: true on an error, as game_load)
bool port_resume_take(void);
bool port_resume_taken(void);
bool port_resume_load(void);
const char *port_build_id(void);
// For the PC's STATE lines: where the game is (resume.cpp)
void port_where(char *text, size_t size);
// input.c, from port_skip_time: a menu of the platform's took the keys, C's pending tap (the inventory) is off
void port_input_menu_closed(void);
// NXEngine's pause screen is up (its keys: port/input.c)
bool port_pause_screen(void);
// The PC's live heap after a debug stage switch (port_switch_stage: the stage, the player's tile), and its debug
// console commands (port_console: NXEngine's console.cpp, "giveweapon 2")
void port_switch_stage(int stage, int x, int y);
void port_console(const char *command);

// Sound: the platform starts its output at PORT_AUDIO_RATE, then calls port_audio_mix() (port/sdl.c: the game's
// audio callback) for each buffer, from its own thread; port_audio_lock (recursive) is SDL_LockAudio's.
// port_audio_start/stop are called under it.
void port_audio_start(int sample_rate);
void port_audio_stop(void);
void port_audio_lock(void);
void port_audio_unlock(void);
void port_audio_mix(int16_t *stereo, int frames); // interleaved left/right
// music.cpp: makes Organya's next beat when the mixer finished one (outside the audio lock: never from the mixer);
// true if another is due. The platform calls it from a task of its own, ahead of the mixer.
bool port_audio_read(void);

#ifdef __cplusplus
}
#endif
