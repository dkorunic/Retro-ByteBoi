// What the platform glue in port/ needs from the platform under it: main/main.c on the ByteBoi (retro-go),
// tools/pc/pc_platform.c on a PC (the smoke test). Everything else of the engine's platform layer is in port/.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

// The buttons, as retro-go's RG_KEY_* (main.c checks they match): the ByteBoi's seven keys and retro-go's virtual
// keys for its combinations (SELECT = C+A, MENU = C+B, OPTION = C+Up). START is C.
enum {
    PORT_KEY_UP = 1 << 0, PORT_KEY_RIGHT = 1 << 1, PORT_KEY_DOWN = 1 << 2, PORT_KEY_LEFT = 1 << 3,
    PORT_KEY_SELECT = 1 << 4, PORT_KEY_START = 1 << 5, PORT_KEY_MENU = 1 << 6, PORT_KEY_OPTION = 1 << 7,
    PORT_KEY_A = 1 << 8, PORT_KEY_B = 1 << 9,
};

#define PORT_WIDTH 320
#define PORT_HEIGHT 200

// The 8-bit indexed frame the engine draws into (PORT_WIDTH x PORT_HEIGHT, no padding), shown by port_present()
uint8_t *port_framebuffer(void);
void port_present(void);
// 256 colours, R, G, B each 0-255
void port_set_palette(const uint8_t *rgb);
// The buttons held now (PORT_KEY_*). The platform may block in here (retro-go's menus).
uint32_t port_buttons(void);
// A monotonic clock
int64_t port_time_us(void);
void port_sleep_us(int us);
// Where the game's files are (GRP, duke3d.cfg, saves): relative paths the engine opens are under it (port/paths.c)
const char *port_data_dir(void);
// The GRP to play (the launcher's choice), or NULL: the game then takes the first duke3d*.grp under port_data_dir()
// (patch 15)
const char *port_grp_file(void);

// Called by the game's main loop once a pass (patch 11), where its state is whole: a power-off saves it here
void port_game_loop(void);

// resume.c, for the platform's power-off: a game in progress (not the title, a demo, a level's end, dead);
// port_resume_store() saves it for the next start (false if there was none or it failed); port_resume_take(), at
// the start, before duke_main(): true if there's one to load (duke_main's "/10"), only once.
bool port_game_in_progress(void);
bool port_resume_store(void);
bool port_resume_take(void);

// saves.c, savegames that survive a power cut (patch 12): written to <name>.tmp (create), put in place whole
// (commit: closes it; false if anything failed, the old save then left as it was); recover before reading <name>.
FILE *port_save_create(const char *name);
bool port_save_commit(FILE *f, const char *name);
void port_save_recover(const char *name);

// Provided by port/ for the platform: after blocking for a while (its own menus), so the game doesn't catch up on the
// time it missed
void port_skip_time(void);

// Sound: the platform starts its output at the game's rate, then calls port_audio_mix() (port/audio.c) for each
// buffer, from its own thread. The lock is recursive: the mixer holds it, and the game around changes to the voices.
// The music player has a lock of its own (music.c): a render takes ms, the game's sound calls needn't wait for it.
void port_audio_start(int sample_rate);
void port_audio_stop(void);
void port_audio_lock(void);
void port_audio_unlock(void);
void port_music_lock(void);
void port_music_unlock(void);
void port_audio_mix(int16_t *stereo, int frames); // interleaved left/right
// music.c: adds the music to port_audio_mix's buffer (after the voices, their lock released); nonzero music samples
// mixed so far (the PC harness's check)
void port_music_mix(int16_t *stereo, int frames);
long port_music_nonzero(void);
