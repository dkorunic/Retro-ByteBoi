// byteboi_game.h's platform on retro-go, the ByteBoi target (v1.1, 2.0, 2.6): Duke's main.c (duke3d/main/main.c)
// without what's Duke's own (its GRP, music lock, CFG, resume). See there for the reasons behind each part.
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_ota_ops.h>
#include <esp_sleep.h>
#include <rg_system.h>
#include "byteboi_game.h"

#define MENU_HOLD_US 500000   // MENU (C+B) held this long: retro-go's menu, over the game's
#define PALETTE_WAIT_US 50000 // a palette change no frame carried by then is sent on the frame shown
#define AUDIO_FRAMES 256      // a buffer of output frames
// The internal DAC's I2S mode can't run under ~19.5 kHz (IDF's i2s_calculate_adc_dac_clock: 160 MHz / (32 x rate)
// must stay under 256): a game's lower rate goes out with each frame repeated
#define DAC_MIN_RATE 20000

static const byteboi_game_t *game;
static rg_app_t *app;
// The game draws into frame (internal RAM: written per pixel; an RGB565 one PSRAM); a finished frame is copied to shown (PSRAM), which
// the display task sends over SPI (~30 ms) while the game draws the next one
static rg_surface_t *frame, *shown;
static SemaphoreHandle_t audio_mutex;
static volatile bool audio_on, audio_parked; // parked: retro-go is taking the output down (RG_EVENT_SHUTDOWN)
static rg_task_t *audio_task_handle; // its stack: 4 KB, OpenTyrian's mixer and synth left 0.8 KB of 3 (esp-emu)
static rg_task_t *read_task_handle;  // game->audio_read's: FatFs reads (Celeste's fopen/fread)
static volatile int audio_repeat = 1, audio_out_rate = 1; // audio_out_rate: the output's, the game's x repeat
// The sound task's time, in us, running totals (32-bit: whole on either core; differences survive the wrap): mixing
// (port_audio_mix, its lock wait included) and waiting for room in the output. Logged once a second by the game's
// frame (log_audio): a line from the sound task could block it on the UART, the gap it would measure
static volatile uint32_t audio_mix_us, audio_wait_us, audio_max_mix_us;

// Power management, Doom's (prboom-go's main.c, patches 11, 18, 20-22): auto-sleep after some minutes without input
// (the screen dims 10 s before; the options' "Auto sleep"), a blinking battery below 15% and a power-off when it's
// empty, both unless charging. The power-off is ByteBoi-Library's shutdown(): deep sleep with no wake-up source. A game
// in progress (game->in_progress) is stored first (game->resume_store) and resumes at the next start: at the game's
// frame (port_game_loop), where its state is whole; without one, or after SAVE_WAIT_US, off without it.
#define DIM_BEFORE_US (10 * 1000000LL)
#define LOW_BATTERY 16.f          // ByteBoi-Library's warning: 15% or less
#define EMPTY_LEVEL 2.f           // its "Battery empty! Shutting down": 1% or less, here for 10 s (EMPTY_US)
#define EMPTY_AT_BOOT 1.f         // its power-off at start-up: 0%
#define EMPTY_US (10 * 1000000LL) // single readings are noisy
#define SAVE_WAIT_US (15 * 1000000LL) // a power-off waits this long for the game's frame to save, then goes without
static const char *SETTING_AUTO_SLEEP = "AutoSleep";
static const int sleep_choices[] = {0, 1, 5, 15, 30}; // minutes, the stock firmware's "Auto shutdown"; 0 = off
static int sleep_minutes = 5;
static bool low_battery;
static const char *off_message;    // a power-off is due (port_game_loop stores the game, then powers off)
static int64_t off_since;
static bool off_due, powering_off; // off_due until a key or the charger cancels it; powering_off: no way back

// A usable reading, not charging; readings under 3 V (a LiPo cuts off before) are no reading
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

// The backlight to percent of the user's brightness, on retro-go's LEDC channel (inverted output), without storing it
static int64_t fade_end; // the ESP32 can't stop a fade, and the next one's start waits for it
static void backlight_fade(int percent, int ms, ledc_fade_mode_t wait)
{
    fade_end = rg_system_timer() + (ms + 20) * 1000LL;
    int duty = 0x1FFF * rg_display_get_backlight() / 100 * percent / 100;
    ledc_set_fade_time_and_start(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty, ms, wait);
}

static bool in_progress(void)
{
    return game->in_progress && game->resume_store && game->in_progress();
}

// The game stored for the next start. retro-go's "Startup: Launcher" starts games once (RG_BOOT_ONCE): it made the
// launcher the next boot when this app started, so this app once more instead
static void store_resume(void)
{
    bool ok = game->resume_store();
    RG_LOGI("Resume %s\n", ok ? "stored" : "not stored");
    if (ok && (app->bootFlags & RG_BOOT_ONCE))
    {
        // shortcut: retro-go's private boot.json key (rg_system.c's SETTING_BOOT_FLAGS), as Doom's and Duke's;
        // recheck on retro-go updates. Deleted first: the same values in memory aren't "changed"
        rg_settings_delete(NS_BOOT, "BootFlags");
        rg_settings_set_number(NS_BOOT, "BootFlags", app->bootFlags);
        rg_settings_commit();
        if (esp_ota_set_boot_partition(esp_ota_get_running_partition()) != ESP_OK)
            RG_LOGE("Resume: not set as the next boot, the save waits for a later start\n");
    }
}

// ByteBoi-Library's shutdown(): backlight and amplifier off and held so in deep sleep, no wake-up source
static void power_off(const char *message, bool save)
{
    powering_off = true; // the save may draw, and power_tick runs in its input reads: no second power-off mid-save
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
    rg_system_sleep(); // the game's shutdown (RG_EVENT_SHUTDOWN), the SD card unmounted, then deep sleep
}

// At every button read, and from every rg_system_tick (patch 40: retro-go's menus too): input, dimming, sleep, battery
static void power_tick(bool input, bool menu)
{
    static int64_t activity, battery_ok;
    static bool dimmed;
    int64_t now = rg_system_timer(), sleep_us = sleep_minutes * 60 * 1000000LL;

    if (powering_off)
        return;
    if (input || !activity)
        activity = now;
    // Dimmed for the last 10 s; a change waits for the last fade (it would stall the game in the LEDC driver), but
    // not before a menu opens: it blocks anyway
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
    bool empty = now - battery_ok >= EMPTY_US, sleep_due = sleep_minutes && now - activity >= sleep_us;

    // Due while its cause lasts: a key or the charger before the game's frame saves cancels it
    if ((sleep_due || empty) && !off_due)
        off_since = now;
    off_due = sleep_due || empty;
    off_message = empty ? "Battery empty: switching off" : NULL;
    if (off_due && (!in_progress() || now - off_since >= SAVE_WAIT_US))
        power_off(off_message, false);
}

static void any_power_tick(void)
{
    static uint32_t keys;
    uint32_t pressed = rg_input_read_gamepad();
    power_tick(pressed != keys, false);
    keys = pressed;
}

bool port_power_off_due(void)
{
    return off_due && !powering_off;
}

void port_game_loop(void)
{
    if (off_due && !powering_off)
        power_off(off_message, in_progress());
}

// A palette change the next port_present carries, else shown is sent again with it (show_palette)
static bool palette_pending;
static int64_t palette_since;

static void show_palette(void)
{
    rg_display_sync(true);
    memcpy(shown->palette, frame->palette, 256 * sizeof(*frame->palette));
    rg_display_submit(shown, 0);
}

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
    if (!low_battery || rg_system_timer() / 500000 % 2 || s->width < 24 || s->height < 12)
        return;
    bool rgb = game->rgb565;
    uint8_t red = rgb ? 0 : nearest_colour(s->palette, 255, 0, 0), black = rgb ? 0 : nearest_colour(s->palette, 0, 0, 0);
    int corner = 4 * s->width + s->width - 20;
    for (int y = 0; y < 7; y++)
        for (int x = 0; x < 16; x++)
        {
            bool body = x < 14, nub = x >= 14 && y >= 2 && y <= 4;
            bool lit = (body && (y == 0 || y == 6 || x == 0 || x == 13)) || nub || (x >= 2 && x <= 3 && y >= 2 && y <= 4);
            if (!lit && !body)
                continue;
            int at = corner + y * s->width + x;
            if (rgb)
                ((uint16_t *)s->data)[at] = lit ? 0x00F8 : 0x0000; // pure red, RG_PIXEL_565_BE's byte order
            else
                ((uint8_t *)s->data)[at] = lit ? red : black;
        }
}

uint8_t *port_framebuffer(void)
{
    return frame->data;
}

static int64_t last_tick; // rg_system_tick's last call: port_present, port_sleep_us

#if configGENERATE_RUN_TIME_STATS
// Once a second with an app's CONFIG_FREERTOS_GENERATE_RUN_TIME_STATS (a diagnostic): each task's CPU time, in % of
// one core, from FreeRTOS's counters (esp_timer us, switched in and out): whether a slow AUDIO mix is the mixing's own
// time or the higher-priority tasks' on its core (rg_display, rg_spi) running over it. Tasks under 2% left out
static void log_cpu(uint32_t span, bool print)
{
    enum { MAX_TASKS = 24 };
    static TaskStatus_t tasks[MAX_TASKS];
    static TaskHandle_t prev_task[MAX_TASKS];
    static configRUN_TIME_COUNTER_TYPE prev_time[MAX_TASKS];
    static int prev_count;
    int count = uxTaskGetSystemState(tasks, MAX_TASKS, NULL);
    char line[200];
    int len = 0;
    for (int i = 0; i < count && print; i++)
    {
        configRUN_TIME_COUNTER_TYPE was = 0;
        for (int j = 0; j < prev_count; j++)
            if (prev_task[j] == tasks[i].xHandle)
                was = prev_time[j];
        int pct = (int)((uint64_t)(uint32_t)(tasks[i].ulRunTimeCounter - was) * 100 / span);
        if (pct >= 2 && len < (int)sizeof(line) - 40)
            len += snprintf(line + len, sizeof(line) - len, " %s %d%%", tasks[i].pcTaskName, pct);
    }
    for (int i = 0; i < count; i++)
        prev_task[i] = tasks[i].xHandle, prev_time[i] = tasks[i].ulRunTimeCounter;
    prev_count = count;
    if (print)
        RG_LOGI("CPU:%s\n", len ? line : " -");
}
#endif

// Once a second: the sound task's share of the time mixing and waiting for the output, its longest mix against a
// buffer's time. Waiting near 0% means the output ran dry (a buzz, gaps, the music slowed): the mixing too slow
static void log_audio(int64_t now)
{
    static int64_t since;
    static uint32_t mix0, wait0;
    if (now - since < 1000000)
        return;
    uint32_t mix = audio_mix_us, wait = audio_wait_us, max = audio_max_mix_us, span = (uint32_t)(now - since);
    audio_max_mix_us = 0;
    if (since && audio_on)
        RG_LOGI("AUDIO: mix %d%%, waits %d%%, longest mix %d us of %d\n", (int)((uint64_t)(mix - mix0) * 100 / span),
                (int)((uint64_t)(wait - wait0) * 100 / span), (int)max, AUDIO_FRAMES * 1000000 / audio_out_rate);
#if configGENERATE_RUN_TIME_STATS
    log_cpu(span, since && audio_on);
#endif
    since = now, mix0 = mix, wait0 = wait;
}

void port_present(void)
{
    int64_t now = rg_system_timer();
    if (!last_tick)
        RG_LOGI("First frame\n");
    rg_display_sync(true); // the previous frame has gone out: shown is free
    memcpy(shown->data, frame->data, game->width * game->height * (game->rgb565 ? 2 : 1));
    if (!game->rgb565)
        memcpy(shown->palette, frame->palette, 256 * sizeof(*frame->palette));
    draw_low_battery(shown);
    rg_display_submit(shown, 0);
    palette_pending = false; // sent with it
    rg_system_tick(last_tick ? now - last_tick : 0);
    last_tick = now;
    log_audio(now);
}

void port_set_palette(const uint8_t *rgb)
{
    for (int i = 0; i < 256; i++, rgb += 3)
    {
        uint16_t c = (rgb[0] >> 3) << 11 | (rgb[1] >> 2) << 5 | rgb[2] >> 3;
        frame->palette[i] = c << 8 | c >> 8; // RG_PIXEL_PAL565_BE
    }
    // A change goes out with the next frame; a second one before it (a fade without new frames) on the frame shown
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

// Without a tick for 3 s retro-go's monitor takes the app for hung: waits that draw no frames tick once a second
void port_sleep_us(int us)
{
    rg_usleep(us);
    int64_t now = rg_system_timer();
    if (now - last_tick >= 1000000)
    {
        rg_system_tick(0);
        last_tick = now;
    }
}

void port_audio_lock(void)
{
    xSemaphoreTakeRecursive(audio_mutex, portMAX_DELAY);
}

void port_audio_unlock(void)
{
    xSemaphoreGiveRecursive(audio_mutex);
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
        uint32_t t0 = (uint32_t)rg_system_timer();
        if (audio_on)
        {
            port_audio_mix((int16_t *)frames, mixed);
            uint32_t mix = (uint32_t)rg_system_timer() - t0;
            audio_mix_us += mix;
            if (mix > audio_max_mix_us)
                audio_max_mix_us = mix;
            for (int i = mixed - 1; i >= 0; i--) // from the end: each copy lands at or after its source
            {
                rg_audio_frame_t f = frames[i];
                for (int k = 0; k < repeat; k++)
                    frames[i * repeat + k] = f;
            }
        }
        else
            memset(frames, 0, sizeof(frames));
        uint32_t t1 = (uint32_t)rg_system_timer();
        rg_audio_submit(frames, mixed * repeat); // blocks while the output is full: paces the mixing
        audio_wait_us += (uint32_t)rg_system_timer() - t1;
    }
}

// game->audio_read's task: below the sound task, which runs while it waits for the card. read_busy is raised before
// audio_parked is read: the shutdown, raising audio_parked, then sees a read that may have begun and waits it out
// (the card is unmounted next)
static volatile bool read_busy;
static void read_task(void *arg)
{
    while (1)
    {
        read_busy = true;
        bool more = !audio_parked && audio_on && game->audio_read();
        read_busy = false;
        if (!more)
            rg_task_delay(10);
    }
}

void port_audio_start(int sample_rate)
{
    audio_repeat = sample_rate >= DAC_MIN_RATE ? 1 : (DAC_MIN_RATE + sample_rate - 1) / sample_rate;
    audio_out_rate = sample_rate * audio_repeat;
    rg_audio_set_sample_rate(audio_out_rate);
    RG_LOGI("Audio: %d Hz, out at %d\n", sample_rate, sample_rate * audio_repeat);
    // Priority 6, rg_display's (core 1): at 2 it ran only when the display task had nothing to do, and a full frame's
    // conversion takes ~73% of the core: a Tyrian level's 2.5 ms mixes took up to 38 ms (AUDIO/CPU lines, a device).
    // Equal, the two alternate at each 1 ms tick; not above: a mixer slower than the output would never block, and
    // starve the display and the buttons
    if (!audio_task_handle)
        audio_task_handle = rg_task_create("game_audio", &audio_task, NULL, 4 * 1024, RG_TASK_PRIORITY_6, 1);
    RG_ASSERT(audio_task_handle, "Out of memory");
    if (game->audio_read && !read_task_handle)
    {
        read_task_handle = rg_task_create("game_read", &read_task, NULL, 4 * 1024, RG_TASK_PRIORITY_1, 1);
        RG_ASSERT(read_task_handle, "Out of memory");
    }
    audio_on = true;
}

void port_audio_stop(void)
{
    audio_on = false;
}

// The game's own exit() (an error, or its Quit): the link wraps it (CMakeLists.txt). Back to retro-go's launcher.
void __wrap_exit(int status)
{
    RG_LOGI("The game exited (%d)\n", status);
    if (status != 0)
        rg_gui_alert(game->name, "Stopped with an error:\nsee the serial log.");
    rg_system_exit();
}

static bool screenshot_handler(const char *filename, int width, int height)
{
    return rg_surface_save_image_file(frame, filename, width, height);
}

static bool state_handler(const char *filename)
{
    rg_gui_alert("Not available", "Use the game's own menu to save and load.");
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
        rg_usleep(50000); // longer than a buffer's mix and submit
        int64_t until = rg_system_timer() + 2000000;
        while (read_busy && rg_system_timer() < until) // a card read under way (a slow card's: no 50 ms bound)
            rg_usleep(1000);
        if (read_busy)
            RG_LOGW("Shutdown: the card read still under way after 2 s\n");
        if (game->shutdown)
            game->shutdown();
    }
    else if (event == RG_EVENT_SPEEDUP)
        rg_system_set_app_speed(1.0f); // retro-go's Speed scales the output rate, not the game
    else if (event == RG_EVENT_REDRAW)
        rg_display_submit(shown, 0);
}

void byteboi_game_run(const byteboi_game_t *g)
{
    const rg_handlers_t handlers = {
        .loadState = &state_handler,
        .saveState = &state_handler,
        .reset = &reset_handler,
        .screenshot = &screenshot_handler,
        .event = &event_handler,
        .options = &options_handler,
    };
    game = g;
    app = rg_system_init(22050, &handlers, NULL); // the rate port_audio_start sets
    sleep_minutes = rg_settings_get_number(NS_APP, SETTING_AUTO_SLEEP, 5);
    gpio_set_direction(BYTEBOI_GPIO_CHARGING, GPIO_MODE_INPUT);
    for (int i = 0; i < 20 && !rg_input_read_battery().present; i++) // retro-go's input task reads it first
        rg_usleep(10000);
    if (battery_below(EMPTY_AT_BOOT)) // as ByteBoi-Library at boot: don't run an empty battery down further
        power_off("Battery empty: switching off", false);
    byteboi_app_power_tick = &any_power_tick; // patch 40
    audio_mutex = xSemaphoreCreateRecursiveMutex();
    // An RGB565 frame (320x240: 150 KB) can't have internal RAM: both in PSRAM
    int format = game->rgb565 ? RG_PIXEL_565_BE : RG_PIXEL_PAL565_BE;
    frame = rg_surface_create(game->width, game->height, format, game->rgb565 ? MEM_SLOW : MEM_FAST);
    shown = rg_surface_create(game->width, game->height, format, MEM_SLOW);
    RG_ASSERT(audio_mutex && frame && shown, "Out of memory");

    rg_storage_mkdir(game->data_dir);
    char path[RG_PATH_MAX];
    if (game->check_rom_file && app->romPath && *app->romPath) // the launcher's file, in any folder under data_dir
        snprintf(path, sizeof(path), "%s", app->romPath);
    else
        snprintf(path, sizeof(path), "%s/%s", game->data_dir, game->data_check);
    if (access(path, F_OK) != 0)
    {
        RG_LOGW("No game data: %s missing\n", path);
        char message[256];
        snprintf(message, sizeof(message), "No game data: copy its files\nto %s\non the SD card.", game->data_dir);
        rg_gui_alert(game->name, message);
        rg_system_exit();
    }
    RG_LOGI("Game data found: %s\n", path);
    // Here, not in a task of its own: app_main mustn't return (retro-go's monitor reads the main task's stack)
    static char *argv[] = {NULL, NULL};
    argv[0] = (char *)game->name;
    exit(game->main(1, argv));
}
