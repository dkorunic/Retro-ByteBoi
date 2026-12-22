// The port's platform (port/port.h) on retro-go: its display, buttons, sound, SD card and menus, on the ByteBoi
// target (v1.1, 2.0, 2.6). The game, chocolate_duke3D, runs in the main task (its 40 KB stack: sdkconfig.defaults).
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_ota_ops.h>
#include <esp_sleep.h>
#include <rg_system.h>
#include "port.h"

void CONFIG_WriteSetup(void); // the game's (Game/src/config.c)

#define DATA_DIR RG_BASE_PATH_ROMS "/duke3d"
#define MENU_HOLD_US 500000           // MENU (C+B) held this long: retro-go's menu, over the game's
#define PALETTE_WAIT_US 50000         // a palette change no frame carried by then is sent on the frame shown
#define AUDIO_FRAMES 256              // a buffer of output frames: 12 ms at 22050 Hz (the game mixes 128)

#define SAME(key) ((int)PORT_KEY_##key == (int)RG_KEY_##key)
_Static_assert(SAME(UP) && SAME(RIGHT) && SAME(DOWN) && SAME(LEFT) && SAME(SELECT) && SAME(START) && SAME(MENU) &&
                   SAME(OPTION) && SAME(A) && SAME(B),
               "port.h's keys are retro-go's");

int duke_main(int argc, char **argv);

static rg_app_t *app;
// The game draws into frame (internal RAM: written per pixel), which it never redraws whole (the status bar only
// when it changes): a finished frame is copied to shown, which the display task sends over SPI (~30 ms) while the
// game draws the next one. The copy, 64 KB to PSRAM, takes ~2 ms.
static rg_surface_t *frame, *shown;
static SemaphoreHandle_t audio_mutex, music_mutex; // the voices', the music player's (port.h)
static volatile bool audio_on, audio_parked; // parked: retro-go is taking the output down (RG_EVENT_SHUTDOWN)
static rg_task_t *audio_task_handle;
// Output frames per mixed one: the internal DAC's I2S mode can't run under ~19.5 kHz (IDF's i2s_calculate_adc_dac_clock:
// 160 MHz / (32 x rate) must stay under 256), so the game's 11025 Hz (patch 07) goes out at 22050, each frame twice
#define DAC_MIN_RATE 20000
static volatile int audio_repeat = 1;

// Power management, Doom's (prboom-go's main.c, patches 11, 18, 20-22): auto-sleep after some minutes without input
// (the screen dims 10 s before; the options' "Auto sleep"), a blinking battery below 15% and a power-off when it's
// empty, both unless charging. The power-off is ByteBoi-Library's shutdown(): deep sleep with no wake-up source
// until the power switch cycles. A game in progress is saved first and resumes at the next start, once
// (port/resume.c): at the game's main loop (port_game_loop), where its state is whole, not in a level's loading.
#define DIM_BEFORE_US (10 * 1000000LL)
// ByteBoi-Library's thresholds (BatteryPopupService, ByteBoi::begin), on its whole percents: below these levels
#define LOW_BATTERY 16.f           // its warning: 15% or less
#define EMPTY_LEVEL 2.f            // its "Battery empty! Shutting down": 1% or less, here for 10 s (EMPTY_US)
#define EMPTY_AT_BOOT 1.f          // its power-off at start-up: 0%
#define EMPTY_US (10 * 1000000LL)  // single readings are noisy
#define SAVE_WAIT_US (15 * 1000000LL) // a power-off waits this long for the main loop to save, then goes without
static const char *SETTING_AUTO_SLEEP = "AutoSleep";
static const int sleep_choices[] = {0, 1, 5, 15, 30}; // minutes, the stock firmware's "Auto shutdown"; 0 = off
static int sleep_minutes = 5;
static bool low_battery;
static const char *off_message;  // a power-off is due (port_game_loop saves the game, then powers off)
static int64_t off_since;
static bool off_due, powering_off; // off_due until a key or the charger cancels it; powering_off: no way back

// A usable reading, not charging: ByteBoi-Library's, on every revision, calibrated or not (target config.h, retro-go
// patch 32). Readings under 3 V (a LiPo cuts off before) are no reading: never a power-off at every boot.
static bool battery_read(rg_battery_t *battery)
{
    *battery = rg_input_read_battery();
    return battery->present && battery->volts >= 3.f && !gpio_get_level(BYTEBOI_GPIO_CHARGING);
}

static bool battery_below(float level)
{
    rg_battery_t battery;
    return battery_read(&battery) && battery.level < level;
}

// Fades the backlight to percent of the user's brightness: on retro-go's backlight LEDC channel (inverted output),
// as rg_display_set_backlight would, without storing the dimmed brightness as the user's setting.
static int64_t fade_end; // when the last fade is done: the ESP32 can't stop one, and the next one's start waits for it
static void backlight_fade(int percent, int ms, ledc_fade_mode_t wait)
{
    fade_end = rg_system_timer() + (ms + 20) * 1000LL;
    int duty = 0x1FFF * rg_display_get_backlight() / 100 * percent / 100;
    ledc_set_fade_time_and_start(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty, ms, wait);
}

// Saves a game in progress for the next start (port/resume.c). retro-go's "Startup: Launcher" starts games once
// (RG_BOOT_ONCE): it made the launcher the next boot when Duke started, so Duke once more instead.
static void store_resume(void)
{
    bool ok = port_resume_store();
    RG_LOGI("Resume %s\n", ok ? "stored" : "not stored");
    if (ok && (app->bootFlags & RG_BOOT_ONCE))
    {
        // shortcut: retro-go's private boot.json key (rg_system.c's SETTING_BOOT_FLAGS), as Doom's; recheck on
        // retro-go updates. Deleted first: retro-go only deleted the file, the same values in memory aren't "changed".
        rg_settings_delete(NS_BOOT, "BootFlags");
        rg_settings_set_number(NS_BOOT, "BootFlags", app->bootFlags);
        rg_settings_commit();
        if (esp_ota_set_boot_partition(esp_ota_get_running_partition()) != ESP_OK)
            RG_LOGE("Resume: Duke not set as the next boot, the save waits for a later Duke start\n");
    }
}

// ByteBoi-Library's shutdown(): backlight and amplifier off and held so in deep sleep, no wake-up source
static void power_off(const char *message, bool save)
{
    powering_off = true; // the save renders, and power_tick runs in its input reads: no second power-off mid-save
    if (save)
        store_resume();
    rg_display_sync(true);
    if (message)
    {
        rg_gui_draw_message("%s", message);
        rg_usleep(2000000);
    }
    backlight_fade(0, 300, LEDC_FADE_WAIT_DONE);
    gpio_hold_en(RG_GPIO_LCD_BCKL); // the inverted LEDC output is high at duty 0: off
#ifdef RG_GPIO_SND_AMP_ENABLE_INVERT
    gpio_set_level(RG_GPIO_SND_AMP_ENABLE, 1);
#else
    gpio_set_level(RG_GPIO_SND_AMP_ENABLE, 0);
#endif
    gpio_hold_en(RG_GPIO_SND_AMP_ENABLE);
    gpio_deep_sleep_hold_en();
    // ESP-IDF 5 counts each domain's users: OFF from none asserted (a reboot, not a power-off); ON then OFF leaves it off
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_ON);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_ON);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_SLOW_MEM, ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_FAST_MEM, ESP_PD_OPTION_OFF);
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_OFF);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    rg_system_sleep(); // the game's sound stops (RG_EVENT_SHUTDOWN), the SD card is unmounted, then deep sleep
}

// At every button read (the game reads them often, menus too; not while retro-go's menus are open): input, dimming,
// sleep, battery. A power-off without a game to save goes now, else at the main loop (or without the save once
// SAVE_WAIT_US passes: the game may wait in a loop of its own, a level's loading or a key's).
static void power_tick(bool input, bool menu)
{
    static int64_t activity, battery_ok;
    static bool dimmed;
    int64_t now = rg_system_timer(), sleep_us = sleep_minutes * 60 * 1000000LL;

    if (powering_off)
        return;
    if (input || !activity)
        activity = now;
    bool sleep_due = sleep_minutes && now - activity >= sleep_us;
    // Dimmed for the last 10 s. A change waits until the last fade is done (it would stall the game in the LEDC
    // driver), but not before a menu opens: it blocks anyway, and this doesn't run while it's open.
    bool dim = sleep_minutes && now - activity >= sleep_us - DIM_BEFORE_US;
    if (dim != dimmed && (now >= fade_end || menu))
    {
        backlight_fade(dim ? 25 : 100, dim ? 500 : 200, LEDC_FADE_NO_WAIT);
        dimmed = dim;
    }

    rg_battery_t battery;
    low_battery = battery_read(&battery) && battery.level < LOW_BATTERY;
    if (!battery_below(EMPTY_LEVEL) || !battery_ok)
        battery_ok = now;
    bool empty = now - battery_ok >= EMPTY_US;

    // Due while its cause lasts: a key or the charger before the main loop saves cancels it
    if ((sleep_due || empty) && !off_due)
        off_since = now;
    off_due = sleep_due || empty;
    off_message = empty ? "Battery empty: switching off" : NULL;
    if (off_due && (!port_game_in_progress() || now - off_since >= SAVE_WAIT_US))
        power_off(off_message, false);
}

// From every rg_system_tick too (patch 40), retro-go's menus' included: port_buttons doesn't run while one blocks,
// and a ByteBoi left in one never slept nor switched off at an empty battery. A game in progress can't be saved
// from there (the menu may have opened in a level's loading): after SAVE_WAIT_US, off without the save.
static void any_power_tick(void)
{
    static uint32_t keys;
    uint32_t pressed = rg_input_read_gamepad();
    power_tick(pressed != keys, false);
    keys = pressed;
}

void port_game_loop(void)
{
    if (off_due)
        power_off(off_message, true);
}

// A palette change the next port_present carries (frame->palette), else shown is sent again with it (show_palette)
static bool palette_pending;
static int64_t palette_since;

static void show_palette(void)
{
    rg_display_sync(true);
    memcpy(shown->palette, frame->palette, 256 * sizeof(*frame->palette));
    rg_display_submit(shown, 0);
}

// The palette entry nearest to r, g, b (0-255): Duke's palette changes (pain, water, night vision)
static uint8_t nearest_colour(const uint16_t *palette, int r, int g, int b)
{
    int best = 0, best_d = INT_MAX;
    for (int i = 0; i < 256; i++)
    {
        uint16_t c = palette[i] << 8 | palette[i] >> 8; // RG_PIXEL_PAL565_BE
        int dr = (c >> 11 << 3) - r, dg = ((c >> 5 & 63) << 2) - g, db = ((c & 31) << 3) - b;
        int d = dr * dr + dg * dg + db * db;
        if (d < best_d)
            best_d = d, best = i;
    }
    return best;
}

// Doom's small red battery, blinking in the top-right corner of the frame sent (not the game's: it stays clean)
static void draw_low_battery(rg_surface_t *s)
{
    if (!low_battery || rg_system_timer() / 500000 % 2)
        return;
    uint8_t red = nearest_colour(s->palette, 255, 0, 0), black = nearest_colour(s->palette, 0, 0, 0);
    uint8_t *corner = (uint8_t *)s->data + 4 * PORT_WIDTH + PORT_WIDTH - 20;
    for (int y = 0; y < 7; y++)
        for (int x = 0; x < 16; x++)
        {
            bool body = x < 14, nub = x >= 14 && y >= 2 && y <= 4;
            bool lit = (body && (y == 0 || y == 6 || x == 0 || x == 13)) || nub || (x >= 2 && x <= 3 && y >= 2 && y <= 4);
            if (lit || body)
                corner[y * PORT_WIDTH + x] = lit ? red : black;
        }
}

uint8_t *port_framebuffer(void)
{
    return frame->data;
}

static int64_t last_tick; // rg_system_tick's last call: port_present, port_sleep_us

void port_present(void)
{
    int64_t now = rg_system_timer();
    rg_display_sync(true); // the previous frame has gone out: shown is free
    memcpy(shown->data, frame->data, PORT_WIDTH * PORT_HEIGHT);
    memcpy(shown->palette, frame->palette, 256 * sizeof(*frame->palette));
    draw_low_battery(shown);
    rg_display_submit(shown, 0);
    palette_pending = false; // sent with it
    rg_system_tick(last_tick ? now - last_tick : 0);
    last_tick = now;
}

void port_set_palette(const uint8_t *rgb)
{
    for (int i = 0; i < 256; i++, rgb += 3)
    {
        uint16_t c = (rgb[0] >> 3) << 11 | (rgb[1] >> 2) << 5 | rgb[2] >> 3;
        frame->palette[i] = c << 8 | c >> 8; // RG_PIXEL_PAL565_BE
    }
    // A change a frame (damage and pickup flashes: displayrest's palto) goes out with that frame: resending the shown
    // one at each cost a whole SPI transfer (~31 ms) the frame then waited for. A second change without a frame
    // between is a fade without new frames (a level's "ENTERING" screen, the shareware's order screens): shown at
    // once on the frame on screen, as SDL's 8-bit screen did. A single change no frame follows: port_buttons sends it.
    if (palette_pending)
        show_palette();
    palette_pending = true;
    palette_since = rg_system_timer();
}

uint32_t port_buttons(void)
{
    static int64_t menu_since;
    static uint32_t prev_keys;
    uint32_t keys = rg_input_read_gamepad();
    int64_t now = rg_system_timer();

    // First: an undimmed screen before a menu opens below. A change only: a key held down (in a bag) isn't play
    power_tick(keys != prev_keys, keys & (RG_KEY_MENU | RG_KEY_OPTION));
    prev_keys = keys;
    if (palette_pending && now - palette_since >= PALETTE_WAIT_US)
    {
        show_palette();
        palette_pending = false;
    }

    if (keys & RG_KEY_OPTION)
    {
        rg_gui_options_menu();
        port_skip_time();
        return 0;
    }
    if (!(keys & RG_KEY_MENU))
        menu_since = 0;
    else if (!menu_since)
        menu_since = now;
    else if (now - menu_since >= MENU_HOLD_US)
    {
        rg_gui_game_menu();
        port_skip_time();
        menu_since = 0;
        return 0;
    }
    return keys;
}

int64_t port_time_us(void)
{
    return rg_system_timer();
}

// Only _idle sleeps: the game's key and sound waits (Duke patch 19), which draw no frames. Without a tick for 3 s
// retro-go's monitor takes the app for hung: a MENU press then shows "App unresponsive", a 2 s hold panics.
void port_sleep_us(int us)
{
    rg_usleep(us);
    int64_t now = rg_system_timer();
    if (now - last_tick >= 1000000) // once a second: a static screen's frame rate in the STATS line
    {
        rg_system_tick(0);
        last_tick = now;
    }
}

const char *port_data_dir(void)
{
    return DATA_DIR;
}

void port_audio_lock(void)
{
    xSemaphoreTakeRecursive(audio_mutex, portMAX_DELAY);
}

void port_audio_unlock(void)
{
    xSemaphoreGiveRecursive(audio_mutex);
}

void port_music_lock(void)
{
    xSemaphoreTakeRecursive(music_mutex, portMAX_DELAY);
}

void port_music_unlock(void)
{
    xSemaphoreGiveRecursive(music_mutex);
}

static void audio_task(void *arg)
{
    static rg_audio_frame_t frames[AUDIO_FRAMES];
    while (1)
    {
        if (audio_parked) // retro-go's submit isn't safe against its output's teardown
        {
            rg_task_delay(100);
            continue;
        }
        int repeat = audio_repeat, mixed = AUDIO_FRAMES / repeat;
        if (audio_on)
        {
            port_audio_mix((int16_t *)frames, mixed);
            for (int i = mixed - 1; i >= 0; i--) // from the end: each copy lands at or after its source
            {
                rg_audio_frame_t f = frames[i];
                for (int k = 0; k < repeat; k++)
                    frames[i * repeat + k] = f;
            }
        }
        else
            memset(frames, 0, sizeof(frames));
        rg_audio_submit(frames, mixed * repeat); // blocks while the output is full: paces the mixing
    }
}

void port_audio_start(int sample_rate)
{
    audio_repeat = sample_rate >= DAC_MIN_RATE ? 1 : (DAC_MIN_RATE + sample_rate - 1) / sample_rate;
    rg_audio_set_sample_rate(sample_rate * audio_repeat);
    // Priority 6, rg_display's (core 1): at 2 it ran only when the display task had nothing to do, and a full frame's
    // conversion takes ~73% of the core: a Tyrian level's 2.5 ms mixes took up to 38 ms (AUDIO/CPU lines, a device).
    // Equal, the two alternate at each 1 ms tick; not above: a mixer slower than the output would never block, and
    // starve the display and the buttons
    if (!audio_task_handle)
        audio_task_handle = rg_task_create("duke_audio", &audio_task, NULL, 3 * 1024, RG_TASK_PRIORITY_6, 1);
    RG_ASSERT(audio_task_handle, "Out of memory");
    audio_on = true;
}

void port_audio_stop(void)
{
    audio_on = false;
}

// The game ends with exit(): its "Quit", or Error() (the message is in the serial log). The link wraps exit()
// (main/CMakeLists.txt). Back to retro-go's launcher.
void __wrap_exit(int status)
{
    RG_LOGI("The game exited (%d)\n", status);
    if (status != 0)
        rg_gui_alert("Duke Nukem 3D", "Stopped with an error:\nsee the serial log.");
    rg_system_exit();
}

static bool screenshot_handler(const char *filename, int width, int height)
{
    return rg_surface_save_image_file(frame, filename, width, height);
}

static bool state_handler(const char *filename)
{
    rg_gui_alert("Not available", "Use the game's own menu (C+B) to save and load.");
    return false;
}

static bool reset_handler(bool hard)
{
    return false;
}

// The options menu's "Auto sleep": cycles through sleep_choices (a stored value not among them counts as the last)
static rg_gui_event_t auto_sleep_cb(rg_gui_option_t *option, rg_gui_event_t event)
{
    int n = RG_COUNT(sleep_choices), i = 0;
    while (i < n - 1 && sleep_choices[i] != sleep_minutes)
        i++;
    if (event == RG_DIALOG_PREV || event == RG_DIALOG_NEXT)
    {
        i = (i + (event == RG_DIALOG_NEXT ? 1 : n - 1)) % n;
        sleep_minutes = sleep_choices[i];
        rg_settings_set_number(NS_APP, SETTING_AUTO_SLEEP, sleep_minutes);
    }
    if (sleep_minutes)
        sprintf(option->value, "%d min", sleep_minutes);
    else
        strcpy(option->value, _("Off"));
    return RG_DIALOG_VOID;
}

static void options_handler(rg_gui_option_t *dest)
{
    *dest++ = (rg_gui_option_t){0, _("Auto sleep"), "-", RG_DIALOG_FLAG_NORMAL, &auto_sleep_cb};
    *dest++ = (rg_gui_option_t)RG_DIALOG_END;
}

static void event_handler(int event, void *arg)
{
    if (event == RG_EVENT_SHUTDOWN)
    {
        audio_on = false;
        audio_parked = true;
        rg_usleep(50000); // as Doom's: longer than a buffer's mix and submit (23 ms)
        // The game writes DUKE3D.CFG only when quit from its own menu: power-off, auto-sleep and retro-go's Quit
        // come here instead (nothing before the setup is read)
        CONFIG_WriteSetup();
    }
    else if (event == RG_EVENT_SPEEDUP)
        rg_system_set_app_speed(1.0f); // retro-go's Speed scales the output rate, not the game (0.5x: under the DAC's minimum)
    else if (event == RG_EVENT_REDRAW)
        rg_display_submit(shown, 0);
}

// The GRP picked in the launcher (any *.grp in its tab), if it's there
const char *port_grp_file(void)
{
    return app->romPath && *app->romPath && access(app->romPath, F_OK) == 0 ? app->romPath : NULL;
}

// Without one, the game's own search (findGRPToUse: duke3d*.grp) ends in a silent exit; tell the player instead
static bool have_grp(void)
{
    if (port_grp_file())
        return true;
    DIR *dir = opendir(DATA_DIR);
    struct dirent *entry;
    bool found = false;
    while (dir && !found && (entry = readdir(dir)))
    {
        size_t len = strlen(entry->d_name);
        found = len >= 10 && !strncasecmp(entry->d_name, "duke3d", 6) && !strcasecmp(entry->d_name + len - 4, ".grp");
    }
    if (dir)
        closedir(dir);
    return found;
}

void app_main(void)
{
    const rg_handlers_t handlers = {
        .loadState = &state_handler,
        .saveState = &state_handler,
        .reset = &reset_handler,
        .screenshot = &screenshot_handler,
        .event = &event_handler,
        .options = &options_handler,
    };
    app = rg_system_init(22050, &handlers, NULL); // the game's 11025 x 2 (port_audio_start)
    sleep_minutes = rg_settings_get_number(NS_APP, SETTING_AUTO_SLEEP, 5);
    gpio_set_direction(BYTEBOI_GPIO_CHARGING, GPIO_MODE_INPUT);
    for (int i = 0; i < 20 && !rg_input_read_battery().present; i++) // retro-go's input task reads it first
        rg_usleep(10000);
    if (battery_below(EMPTY_AT_BOOT)) // as ByteBoi-Library at boot: don't run an empty battery down further
        power_off("Battery empty: switching off", false);
    byteboi_app_power_tick = &any_power_tick; // patch 40
    audio_mutex = xSemaphoreCreateRecursiveMutex();
    music_mutex = xSemaphoreCreateRecursiveMutex();
    frame = rg_surface_create(PORT_WIDTH, PORT_HEIGHT, RG_PIXEL_PAL565_BE, MEM_FAST);
    shown = rg_surface_create(PORT_WIDTH, PORT_HEIGHT, RG_PIXEL_PAL565_BE, MEM_SLOW);
    RG_ASSERT(audio_mutex && music_mutex && frame && shown, "Out of memory");

    rg_storage_mkdir(DATA_DIR);
    if (!have_grp())
    {
        rg_gui_alert("Duke Nukem 3D", "No game data: copy DUKE3D.GRP\n(shareware or full game)\nto " DATA_DIR "\non the SD card.");
        rg_system_exit();
    }
    bool resume = port_resume_take();
    RG_LOGI("Resume: %s\n", resume ? "loading the stored game" : "none");
    // Here, not in a task of its own: app_main mustn't return (retro-go's monitor reads the main task's stack)
    static char *argv[] = {"duke3d", "/10", NULL}; // /10: load the resume save (patch 11)
    duke_main(resume ? 2 : 1, argv);
    exit(0);
}
