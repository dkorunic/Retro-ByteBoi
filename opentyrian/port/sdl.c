// port/SDL.h's calls on port.h: the clock, the audio device (its callback run by port_audio_mix), 8-bit surfaces,
// logging, key names, and the subsystems OpenTyrian may ask for that the ByteBoi hasn't (window, mouse, joysticks,
// text input), which report none.
#include <stdlib.h>
#include "SDL.h"
#include "port.h"

size_t SDL_strlcpy(char *dst, const char *src, size_t size)
{
    size_t len = strlen(src);
    if (size)
    {
        size_t n = len < size - 1 ? len : size - 1;
        memcpy(dst, src, n);
        dst[n] = 0;
    }
    return len;
}

int SDL_Init(Uint32 flags) { return SDL_InitSubSystem(flags); }
int SDL_InitSubSystem(Uint32 flags) { return 0; }
void SDL_QuitSubSystem(Uint32 flags) {}
void SDL_Quit(void) {}
const char *SDL_GetError(void) { return "not on the ByteBoi"; }
char *SDL_GetBasePath(void) { return NULL; } // file.c then takes -t's data directory and XDG_CONFIG_HOME's
int SDL_GetNumVideoDisplays(void) { return 1; }
SDL_bool SDL_SetHint(const char *name, const char *value) { return SDL_FALSE; }
int SDL_ShowSimpleMessageBox(Uint32 flags, const char *title, const char *message, void *window) { return 0; }

// Logging: to stdout, as retro-go logs
static void log_output(void *userdata, int category, SDL_LogPriority priority, const char *message)
{
    printf("[tyrian] %s\n", message);
}
void SDL_LogSetPriority(int category, SDL_LogPriority priority) {}
void SDL_LogGetOutputFunction(SDL_LogOutputFunction *callback, void **userdata)
{
    *callback = log_output;
    *userdata = NULL;
}
void SDL_LogMessageV(int category, SDL_LogPriority priority, const char *fmt, va_list ap)
{
    char message[256];
    vsnprintf(message, sizeof(message), fmt, ap);
    log_output(NULL, category, priority, message);
}
void SDL_LogMessage(int category, SDL_LogPriority priority, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    SDL_LogMessageV(category, priority, fmt, ap);
    va_end(ap);
}
void SDL_Log(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    SDL_LogMessageV(SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_PRIORITY_INFO, fmt, ap);
    va_end(ap);
}

// Time: port.h's clock, less the time the platform blocked in its menus (port_skip_time)
static int64_t skipped_us, last_us;
static bool skip_due;
Uint64 SDL_GetTicks64(void)
{
    int64_t now = port_time_us();
    if (skip_due) // resume where the game last looked: it doesn't run the missed frames
        skipped_us = now - last_us, skip_due = false;
    last_us = now - skipped_us;
    return (Uint64)(last_us / 1000);
}
Uint32 SDL_GetTicks(void) { return (Uint32)SDL_GetTicks64(); }
void SDL_Delay(Uint32 ms) { port_sleep_us((int)ms * 1000); }
void port_skip_time(void) { skip_due = true; }

// Surfaces: 8-bit, packed (pitch = width), as the game writes them
static SDL_PixelFormat format8 = {0, 8, 1};
SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int w, int h, int depth, Uint32 rm, Uint32 gm, Uint32 bm, Uint32 am)
{
    if (depth != 8)
        return NULL;
    SDL_Surface *s = calloc(1, sizeof(*s));
    if (!s || !(s->pixels = calloc(w, h)))
    {
        free(s);
        return NULL;
    }
    s->format = &format8;
    s->w = w, s->h = h, s->pitch = w;
    return s;
}
void SDL_FreeSurface(SDL_Surface *s)
{
    if (s)
        free(s->pixels), free(s);
}
int SDL_FillRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
    SDL_Rect r = rect ? *rect : (SDL_Rect){0, 0, dst->w, dst->h};
    int x0 = r.x < 0 ? 0 : r.x, y0 = r.y < 0 ? 0 : r.y;
    int x1 = r.x + r.w > dst->w ? dst->w : r.x + r.w, y1 = r.y + r.h > dst->h ? dst->h : r.y + r.h;
    for (int y = y0; y < y1; y++)
        memset((Uint8 *)dst->pixels + y * dst->pitch + x0, (int)color, x1 > x0 ? x1 - x0 : 0);
    return 0;
}
// Whole surfaces of one size only (game_menu.c's one call)
int SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect)
{
    if (srcrect || dstrect || src->w != dst->w || src->h != dst->h)
        return -1;
    memcpy(dst->pixels, src->pixels, (size_t)src->pitch * src->h);
    return 0;
}
Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b) { return (Uint32)r << 16 | g << 8 | b; }

// Key names, SDL's, for the configuration file's key bindings
static const struct { SDL_Scancode code; const char *name; } key_names[] = {
    {SDL_SCANCODE_RETURN, "Return"}, {SDL_SCANCODE_ESCAPE, "Escape"}, {SDL_SCANCODE_BACKSPACE, "Backspace"},
    {SDL_SCANCODE_TAB, "Tab"}, {SDL_SCANCODE_SPACE, "Space"}, {SDL_SCANCODE_MINUS, "-"}, {SDL_SCANCODE_EQUALS, "="},
    {SDL_SCANCODE_LEFTBRACKET, "["}, {SDL_SCANCODE_RIGHTBRACKET, "]"}, {SDL_SCANCODE_BACKSLASH, "\\"},
    {SDL_SCANCODE_SEMICOLON, ";"}, {SDL_SCANCODE_APOSTROPHE, "'"}, {SDL_SCANCODE_GRAVE, "`"},
    {SDL_SCANCODE_COMMA, ","}, {SDL_SCANCODE_PERIOD, "."}, {SDL_SCANCODE_SLASH, "/"},
    {SDL_SCANCODE_CAPSLOCK, "CapsLock"}, {SDL_SCANCODE_PRINTSCREEN, "PrintScreen"},
    {SDL_SCANCODE_SCROLLLOCK, "ScrollLock"}, {SDL_SCANCODE_PAUSE, "Pause"}, {SDL_SCANCODE_INSERT, "Insert"},
    {SDL_SCANCODE_HOME, "Home"}, {SDL_SCANCODE_PAGEUP, "PageUp"}, {SDL_SCANCODE_DELETE, "Delete"},
    {SDL_SCANCODE_END, "End"}, {SDL_SCANCODE_PAGEDOWN, "PageDown"}, {SDL_SCANCODE_RIGHT, "Right"},
    {SDL_SCANCODE_LEFT, "Left"}, {SDL_SCANCODE_DOWN, "Down"}, {SDL_SCANCODE_UP, "Up"},
    {SDL_SCANCODE_NUMLOCKCLEAR, "Numlock"}, {SDL_SCANCODE_KP_DIVIDE, "Keypad /"},
    {SDL_SCANCODE_KP_MULTIPLY, "Keypad *"}, {SDL_SCANCODE_KP_MINUS, "Keypad -"}, {SDL_SCANCODE_KP_PLUS, "Keypad +"},
    {SDL_SCANCODE_KP_ENTER, "Keypad Enter"}, {SDL_SCANCODE_KP_PERIOD, "Keypad ."},
    {SDL_SCANCODE_LCTRL, "Left Ctrl"}, {SDL_SCANCODE_LSHIFT, "Left Shift"}, {SDL_SCANCODE_LALT, "Left Alt"},
    {SDL_SCANCODE_LGUI, "Left GUI"}, {SDL_SCANCODE_RCTRL, "Right Ctrl"}, {SDL_SCANCODE_RSHIFT, "Right Shift"},
    {SDL_SCANCODE_RALT, "Right Alt"}, {SDL_SCANCODE_RGUI, "Right GUI"},
};
const char *SDL_GetScancodeName(SDL_Scancode code)
{
    static char name[16];
    if (code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_Z)
        return name[0] = 'A' + code - SDL_SCANCODE_A, name[1] = 0, name;
    if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_0)
        return name[0] = code == SDL_SCANCODE_0 ? '0' : '1' + code - SDL_SCANCODE_1, name[1] = 0, name;
    if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F12)
        return snprintf(name, sizeof(name), "F%d", 1 + code - SDL_SCANCODE_F1), name;
    if (code >= SDL_SCANCODE_KP_1 && code <= SDL_SCANCODE_KP_0)
        return snprintf(name, sizeof(name), "Keypad %d", code == SDL_SCANCODE_KP_0 ? 0 : 1 + code - SDL_SCANCODE_KP_1), name;
    for (size_t i = 0; i < sizeof(key_names) / sizeof(*key_names); i++)
        if (key_names[i].code == code)
            return key_names[i].name;
    return "";
}
SDL_Scancode SDL_GetScancodeFromName(const char *name)
{
    if (!name || !*name)
        return SDL_SCANCODE_UNKNOWN;
    for (int code = 1; code < SDL_NUM_SCANCODES; code++)
        if (*SDL_GetScancodeName(code) && !strcasecmp(SDL_GetScancodeName(code), name))
            return code;
    return SDL_SCANCODE_UNKNOWN;
}
SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode code)
{
    static const char punct[] = {'\r', 27, 8, '\t', ' ', '-', '=', '[', ']', '\\', '#', ';', '\'', '`', ',', '.', '/'};
    if (code >= SDL_SCANCODE_A && code <= SDL_SCANCODE_Z)
        return 'a' + code - SDL_SCANCODE_A;
    if (code >= SDL_SCANCODE_1 && code <= SDL_SCANCODE_0)
        return code == SDL_SCANCODE_0 ? '0' : '1' + code - SDL_SCANCODE_1;
    if (code >= SDL_SCANCODE_RETURN && code <= SDL_SCANCODE_SLASH)
        return punct[code - SDL_SCANCODE_RETURN];
    return code ? SDL_SCANCODE_TO_KEYCODE(code) : SDLK_UNKNOWN;
}
void SDL_StartTextInput(void) {}
void SDL_StopTextInput(void) {}
int SDL_ShowCursor(int toggle) { return SDL_DISABLE; }
int SDL_SetRelativeMouseMode(SDL_bool enabled) { return -1; }

// Joysticks: none
int SDL_NumJoysticks(void) { return 0; }
SDL_Joystick *SDL_JoystickOpen(int index) { return NULL; }
void SDL_JoystickClose(SDL_Joystick *joystick) {}
const char *SDL_JoystickName(SDL_Joystick *joystick) { return ""; }
int SDL_JoystickNumAxes(SDL_Joystick *joystick) { return 0; }
int SDL_JoystickNumButtons(SDL_Joystick *joystick) { return 0; }
int SDL_JoystickNumHats(SDL_Joystick *joystick) { return 0; }
Sint16 SDL_JoystickGetAxis(SDL_Joystick *joystick, int axis) { return 0; }
Uint8 SDL_JoystickGetButton(SDL_Joystick *joystick, int button) { return 0; }
Uint8 SDL_JoystickGetHat(SDL_Joystick *joystick, int hat) { return SDL_HAT_CENTERED; }
void SDL_JoystickUpdate(void) {}
int SDL_JoystickEventState(int state) { return SDL_IGNORE; }

// Audio: the game's callback fills mono S16 at PORT_AUDIO_RATE; port_audio_mix spreads it to both channels
static SDL_AudioSpec device;
static bool device_open, device_paused = true;
SDL_AudioDeviceID SDL_OpenAudioDevice(const char *name, int iscapture, const SDL_AudioSpec *desired,
                                      SDL_AudioSpec *obtained, int allowed_changes)
{
    if (device_open || iscapture || desired->format != AUDIO_S16SYS || desired->channels != 1)
        return 0;
    device = *desired;
    device.freq = PORT_AUDIO_RATE;
    device.samples = 256;
    device.silence = 0;
    device.size = device.samples * 2;
    if (obtained)
        *obtained = device;
    device_open = true;
    device_paused = true;
    return 1;
}
// Under the audio lock, as SDL's: once these return the callback isn't running (the game frees what it mixes from)
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev)
{
    port_audio_lock();
    if (device_open)
    {
        port_audio_stop();
        device_open = false;
    }
    port_audio_unlock();
}
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause_on)
{
    port_audio_lock();
    if (device_open && device_paused != !!pause_on)
    {
        device_paused = !!pause_on;
        if (device_paused)
            port_audio_stop();
        else
            port_audio_start(PORT_AUDIO_RATE);
    }
    port_audio_unlock();
}
void SDL_LockAudioDevice(SDL_AudioDeviceID dev) { port_audio_lock(); }
void SDL_UnlockAudioDevice(SDL_AudioDeviceID dev) { port_audio_unlock(); }

void port_audio_mix(int16_t *stereo, int frames)
{
    // The mono samples go to the second half of the stereo buffer, then spread from the front: no other buffer
    int16_t *mono = stereo + frames;
    port_audio_lock();
    if (device_open && !device_paused)
        device.callback(device.userdata, (Uint8 *)mono, frames * (int)sizeof(*mono));
    else
        memset(mono, 0, frames * sizeof(*mono));
    port_audio_unlock();
    for (int i = 0; i < frames; i++)
        stereo[2 * i] = stereo[2 * i + 1] = mono[i];
}

int SDL_BuildAudioCVT(SDL_AudioCVT *cvt, SDL_AudioFormat src_format, Uint8 src_channels, int src_rate,
                      SDL_AudioFormat dst_format, Uint8 dst_channels, int dst_rate)
{
    memset(cvt, 0, sizeof(*cvt));
    if (src_format != AUDIO_S8 || dst_format != AUDIO_S16SYS || src_channels != 1 || dst_channels != 1 ||
        src_rate <= 0 || dst_rate % src_rate)
        return -1;
    cvt->needed = 1;
    cvt->src_format = src_format, cvt->dst_format = dst_format;
    cvt->rate_mult = dst_rate / src_rate;
    cvt->len_mult = 2 * cvt->rate_mult;
    cvt->len_ratio = cvt->len_mult;
    return 1;
}
// In place, from the end: each S8 sample becomes rate_mult S16 ones
int SDL_ConvertAudio(SDL_AudioCVT *cvt)
{
    Sint16 *out = (Sint16 *)cvt->buf;
    const Sint8 *in = (const Sint8 *)cvt->buf;
    for (int i = cvt->len - 1; i >= 0; i--)
        for (int k = cvt->rate_mult - 1; k >= 0; k--)
            out[i * cvt->rate_mult + k] = (Sint16)(in[i] * 256);
    cvt->len_cvt = cvt->len * cvt->len_mult;
    return 0;
}
