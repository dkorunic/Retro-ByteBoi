// A native game port as a retro-go app on the ByteBoi (the more-games image's games): the platform under the port's
// own layer (its port/port.h), from Duke's main.c (duke3d/main/main.c, which keeps its own copy): an 8-bit indexed
// frame sent by the display task while the next one renders, retro-go's buttons with its menus on a held MENU and on
// OPTION, sound pulled by a task of its own on core 1, and Doom's power management (auto-sleep, battery, power-off).
// The app's main.c fills a byteboi_game_t and calls byteboi_game_run from app_main; the port provides the two
// functions at the end. tools/patch_retro_go.sh puts this directory in the retro-go tree as components/byteboi_game.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    const char *name;       // for messages: "OpenTyrian"
    const char *data_dir;   // the game's data on the SD card, made if missing: RG_BASE_PATH_ROMS "/tyrian"
    const char *data_check; // a file in data_dir the game can't start without: tells the player instead
    bool check_rom_file;    // the launcher's file (anywhere under data_dir) instead of data_check, when it gave one
    int width, height;      // the frame, 8-bit indexed: port_framebuffer()
    bool rgb565;            // the frame is 16-bit RGB565 big-endian instead (no palette: port_set_palette unused)
    int (*main)(int argc, char **argv); // runs the game (from app_main, the main task); returning quits to the launcher
    void (*shutdown)(void); // retro-go is switching off or leaving (RG_EVENT_SHUTDOWN): settings to keep; may be NULL
    // Resume on power-off, both or neither (NULL): is a game in progress, worth keeping for the next start; store it
    // (called from the game's frame, port_game_loop; the game loads it at its next start, once)
    bool (*in_progress)(void);
    bool (*resume_store)(void);
    // Reads the sound's data from the card ahead of the mixer, from a task of its own (the sound task must never
    // wait for the card: its output would run dry and repeat): called again at once while it returns true, else
    // after 10 ms. May be NULL.
    bool (*audio_read)(void);
} byteboi_game_t;

void byteboi_game_run(const byteboi_game_t *game); // doesn't return

// What the platform provides, under these names (the ports' port.h declare them alike: a port's main.c includes both)
uint8_t *port_framebuffer(void); // width x height pixels, no padding
void port_present(void);
void port_set_palette(const uint8_t *rgb); // 256 colours, R, G, B each 0-255
uint32_t port_buttons(void);               // RG_KEY_*; retro-go's menus open (and block) in here
int64_t port_time_us(void);
void port_sleep_us(int us);
void port_game_loop(void); // once a game frame, where its state is whole: a due power-off stores the game and goes
bool port_power_off_due(void); // a power-off waits for port_game_loop: a wait for a key may end early to reach it
void port_audio_start(int sample_rate);
void port_audio_stop(void);
void port_audio_lock(void); // recursive
void port_audio_unlock(void);

// What the port provides: its mixer (interleaved stereo, called under port_audio_lock from the sound task), and
// what it does after the game was held up a while (retro-go's menus) so it doesn't catch up on the time missed
void port_audio_mix(int16_t *stereo, int frames);
void port_skip_time(void);
