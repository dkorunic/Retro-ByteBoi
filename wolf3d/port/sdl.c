// port/SDL3/SDL.h's calls on port.h. Video: Wolf4SDL draws into an 8-bit surface (screenBuffer), blits it to the
// window's surface (screen: SDL_PIXELFORMAT_PORT_SCREEN here, 8-bit, taking the source's palette) and shows that
// through a texture: SDL_UpdateTexture copies screen's pixels to the frame and sends its palette when it changed,
// SDL_RenderPresent presents. Audio: the stream's callback (the game's mixer) runs in port_audio_mix, under
// port_audio_lock, which is also the game's one mutex. Time: port.h's clock less the time spent in retro-go's menus.
#include <stdio.h>
#include "SDL3/SDL.h"
#include "port.h"

bool SDL_Init(Uint32 flags) { return true; }
void SDL_Quit(void) {}
const char *SDL_GetError(void) { return "not on the ByteBoi"; }
bool SDL_SetHint(const char *name, const char *value) { return true; }
char *SDL_GetPrefPath(const char *org, const char *app) { return NULL; } // --configdir names it
const char *SDL_GetBasePath(void) { return NULL; }
bool SDL_ShowSimpleMessageBox(Uint32 flags, const char *title, const char *message, void *window)
{
    printf("%s: %s\n", title, message);
    return true;
}

// Time
static int64_t skipped_us, last_us;
static bool skip_due;
Uint64 SDL_GetTicks(void)
{
    int64_t now = port_time_us();
    if (skip_due) // resume where the game last looked: it doesn't run the missed tics
        skipped_us = now - last_us, skip_due = false;
    last_us = now - skipped_us;
    return (Uint64)(last_us / 1000);
}
void SDL_Delay(Uint32 ms) { port_sleep_us(ms > 1000000 ? 1000000000 : (int)ms * 1000); }
void port_skip_time(void) { skip_due = true; }

// Surfaces: 8-bit, packed (pitch = width)
static SDL_Surface *screen; // the window's surface (one: id_vl.cpp's screen), shown by SDL_UpdateTexture
SDL_Surface *SDL_CreateSurface(int width, int height, SDL_PixelFormat format)
{
    if (width <= 0 || height <= 0 || (format != SDL_PIXELFORMAT_INDEX8 && format != SDL_PIXELFORMAT_PORT_SCREEN))
        return NULL;
    SDL_Surface *s = calloc(1, sizeof(*s));
    if (!s || !(s->pixels = calloc(width, height)))
    {
        free(s);
        return NULL;
    }
    s->format = format;
    s->w = width, s->h = height, s->pitch = width;
    s->refcount = 1;
    if (format == SDL_PIXELFORMAT_PORT_SCREEN)
        screen = s;
    return s;
}
void SDL_DestroySurface(SDL_Surface *s)
{
    if (!s)
        return;
    if (s == screen)
        screen = NULL;
    free(s->pixels);
    free(s);
}
bool SDL_LockSurface(SDL_Surface *s) { return true; }
void SDL_UnlockSurface(SDL_Surface *s) {}
SDL_Palette *SDL_CreatePalette(int ncolors)
{
    SDL_Palette *p = calloc(1, sizeof(*p));
    if (p && !(p->colors = calloc(ncolors, sizeof(SDL_Color))))
        free(p), p = NULL;
    if (p)
        p->ncolors = ncolors, p->refcount = 1;
    return p;
}
bool SDL_SetPaletteColors(SDL_Palette *p, const SDL_Color *colors, int first, int n)
{
    if (!p || first < 0 || n < 0 || first + n > p->ncolors)
        return false;
    memcpy(p->colors + first, colors, n * sizeof(*colors));
    return true;
}
void SDL_DestroyPalette(SDL_Palette *p)
{
    if (p)
        free(p->colors), free(p);
}
bool SDL_SetSurfacePalette(SDL_Surface *s, SDL_Palette *p) // a copy: the game destroys its palette at once
{
    if (!s || !p)
        return false;
    memcpy(s->colors, p->colors, (p->ncolors < 256 ? p->ncolors : 256) * sizeof(SDL_Color));
    return true;
}

// r clipped to the surface; false if nothing is left
static bool clip(const SDL_Surface *s, SDL_Rect *r)
{
    int x1 = r->x + r->w > s->w ? s->w : r->x + r->w, y1 = r->y + r->h > s->h ? s->h : r->y + r->h;
    r->x = r->x < 0 ? 0 : r->x, r->y = r->y < 0 ? 0 : r->y;
    r->w = x1 - r->x, r->h = y1 - r->y;
    return r->w > 0 && r->h > 0;
}
bool SDL_FillSurfaceRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color)
{
    SDL_Rect r = rect ? *rect : (SDL_Rect){0, 0, dst->w, dst->h};
    if (clip(dst, &r))
        for (int y = r.y; y < r.y + r.h; y++)
            memset((Uint8 *)dst->pixels + y * dst->pitch + r.x, (int)color, r.w);
    return true;
}
// The pixels as they are (8-bit to 8-bit); into the window's surface with the source's palette too
bool SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect)
{
    SDL_Rect s = srcrect ? *srcrect : (SDL_Rect){0, 0, src->w, src->h};
    if (!clip(src, &s))
        return true;
    SDL_Rect d = {dstrect ? dstrect->x : 0, dstrect ? dstrect->y : 0, s.w, s.h};
    int dx = d.x, dy = d.y;
    if (!clip(dst, &d))
        return true;
    s.x += d.x - dx, s.y += d.y - dy; // what clipping the destination cut off
    for (int y = 0; y < d.h; y++)
        memmove((Uint8 *)dst->pixels + (d.y + y) * dst->pitch + d.x,
                (const Uint8 *)src->pixels + (s.y + y) * src->pitch + s.x, d.w);
    if (dst->format == SDL_PIXELFORMAT_PORT_SCREEN && src->format != SDL_PIXELFORMAT_PORT_SCREEN)
        memcpy(dst->colors, src->colors, sizeof(dst->colors));
    return true;
}
// The palette index of that colour (FizzleFade writes curpal's colours into the window's surface): exact, else nearest
Uint32 SDL_MapSurfaceRGB(SDL_Surface *s, Uint8 r, Uint8 g, Uint8 b)
{
    int best = 0, best_d = 1 << 30;
    for (int i = 0; i < 256 && best_d; i++)
    {
        int dr = s->colors[i].r - r, dg = s->colors[i].g - g, db = s->colors[i].b - b, d = dr * dr + dg * dg + db * db;
        if (d < best_d)
            best = i, best_d = d;
    }
    return (Uint32)best;
}
bool SDL_SaveBMP(SDL_Surface *s, const char *file) { return false; }

// Window, renderer and texture: tokens; the texture's update is the frame
static int window_token, renderer_token, texture_token;
SDL_Window *SDL_CreateWindow(const char *title, int w, int h, SDL_WindowFlags flags)
{
    if (w != PORT_WIDTH || h != PORT_HEIGHT)
    {
        printf("Wolf3D: a %dx%d window: only %dx%d (--res)\n", w, h, PORT_WIDTH, PORT_HEIGHT);
        return NULL;
    }
    return (SDL_Window *)&window_token;
}
void SDL_DestroyWindow(SDL_Window *window) {}
bool SDL_SetWindowMinimumSize(SDL_Window *window, int w, int h) { return true; }
SDL_PixelFormat SDL_GetWindowPixelFormat(SDL_Window *window) { return SDL_PIXELFORMAT_PORT_SCREEN; }
bool SDL_GetWindowSize(SDL_Window *window, int *w, int *h)
{
    if (w)
        *w = PORT_WIDTH;
    if (h)
        *h = PORT_HEIGHT;
    return true;
}
bool SDL_SetWindowSize(SDL_Window *window, int w, int h) { return false; }
bool SDL_SetWindowFullscreen(SDL_Window *window, bool fullscreen) { return false; }
bool SDL_SyncWindow(SDL_Window *window) { return true; }
SDL_WindowID SDL_GetWindowID(SDL_Window *window) { return 1; }
SDL_Renderer *SDL_CreateRenderer(SDL_Window *window, const char *name) { return (SDL_Renderer *)&renderer_token; }
void SDL_DestroyRenderer(SDL_Renderer *renderer) {}
bool SDL_SetRenderVSync(SDL_Renderer *renderer, int vsync) { return true; }
bool SDL_SetRenderLogicalPresentation(SDL_Renderer *r, int w, int h, SDL_RendererLogicalPresentation mode) { return true; }
SDL_Texture *SDL_CreateTexture(SDL_Renderer *r, SDL_PixelFormat format, SDL_TextureAccess access, int w, int h)
{
    return w == PORT_WIDTH && h == PORT_HEIGHT ? (SDL_Texture *)&texture_token : NULL;
}
void SDL_DestroyTexture(SDL_Texture *texture) {}
bool SDL_SetTextureScaleMode(SDL_Texture *texture, SDL_ScaleMode mode) { return true; }
bool SDL_UpdateTexture(SDL_Texture *texture, const SDL_Rect *rect, const void *pixels, int pitch)
{
    static SDL_Color sent[256];
    static bool sent_once;
    if (rect || !screen || pixels != screen->pixels) // only ever the window's surface, whole (VL_Flip)
        return false;
    uint8_t *frame = port_framebuffer();
    for (int y = 0; y < PORT_HEIGHT; y++)
        memcpy(frame + y * PORT_WIDTH, (const Uint8 *)pixels + y * pitch, PORT_WIDTH);
    if (!sent_once || memcmp(sent, screen->colors, sizeof(sent)))
    {
        uint8_t rgb[256 * 3];
        for (int i = 0; i < 256; i++)
            rgb[3 * i] = screen->colors[i].r, rgb[3 * i + 1] = screen->colors[i].g, rgb[3 * i + 2] = screen->colors[i].b;
        port_set_palette(rgb);
        memcpy(sent, screen->colors, sizeof(sent));
        sent_once = true;
    }
    return true;
}
bool SDL_RenderClear(SDL_Renderer *renderer) { return true; }
bool SDL_RenderTexture(SDL_Renderer *renderer, SDL_Texture *texture, const void *srcrect, const void *dstrect) { return true; }
bool SDL_RenderPresent(SDL_Renderer *renderer)
{
    port_present();
    return true;
}

SDL_Keymod SDL_GetModState(void) { return SDL_KMOD_NONE; }
bool SDL_WaitEvent(SDL_Event *event)
{
    while (!SDL_PollEvent(event))
        port_sleep_us(5000);
    return true;
}

// Mouse and joysticks: none
Uint32 SDL_GetRelativeMouseState(float *x, float *y)
{
    if (x)
        *x = 0;
    if (y)
        *y = 0;
    return 0;
}
bool SDL_SetWindowRelativeMouseMode(SDL_Window *window, bool enabled) { return false; }
void SDL_WarpMouseInWindow(SDL_Window *window, float x, float y) {}
SDL_JoystickID *SDL_GetJoysticks(int *count)
{
    if (count)
        *count = 0;
    return NULL;
}
SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID id) { return NULL; }
void SDL_CloseJoystick(SDL_Joystick *joystick) {}
int SDL_GetNumJoystickButtons(SDL_Joystick *joystick) { return 0; }
int SDL_GetNumJoystickHats(SDL_Joystick *joystick) { return 0; }
Sint16 SDL_GetJoystickAxis(SDL_Joystick *joystick, int axis) { return 0; }
Uint8 SDL_GetJoystickHat(SDL_Joystick *joystick, int hat) { return 0; }
bool SDL_GetJoystickButton(SDL_Joystick *joystick, int button) { return false; }
void SDL_UpdateJoysticks(void) {}
void SDL_SetJoystickEventsEnabled(bool enabled) {}

// Audio: one stream, S16 stereo at PORT_AUDIO_RATE
static struct
{
    SDL_AudioStreamCallback callback;
    void *userdata;
    bool open, playing;
    Uint8 *out; // port_audio_mix's buffer while the callback runs, and the room left in it
    int out_left;
} stream;
SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec,
                                           SDL_AudioStreamCallback callback, void *userdata)
{
    if (stream.open || !spec || spec->format != SDL_AUDIO_S16 || spec->channels != 2 || spec->freq != PORT_AUDIO_RATE ||
        !callback)
        return NULL;
    port_audio_lock();
    stream.callback = callback, stream.userdata = userdata, stream.open = true;
    port_audio_unlock();
    return (SDL_AudioStream *)&stream;
}
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *s)
{
    port_audio_lock();
    if (stream.open && !stream.playing)
        port_audio_start(PORT_AUDIO_RATE);
    stream.playing = stream.open;
    port_audio_unlock();
    return stream.open;
}
void SDL_DestroyAudioStream(SDL_AudioStream *s)
{
    port_audio_lock();
    if (stream.playing)
        port_audio_stop();
    stream.open = stream.playing = false;
    port_audio_unlock();
}
bool SDL_PutAudioStreamData(SDL_AudioStream *s, const void *buf, int len)
{
    int n = len < stream.out_left ? len : stream.out_left;
    if (n > 0)
        memcpy(stream.out, buf, n), stream.out += n, stream.out_left -= n;
    return true;
}
void port_audio_mix(int16_t *stereo, int frames)
{
    port_audio_lock();
    stream.out = (Uint8 *)stereo, stream.out_left = frames * 4;
    if (stream.playing)
        stream.callback(stream.userdata, (SDL_AudioStream *)&stream, frames * 4, frames * 4);
    memset(stream.out, 0, stream.out_left);
    stream.out_left = 0;
    port_audio_unlock();
}
// The game's mutex (its audio's)
static int mutex_token;
SDL_Mutex *SDL_CreateMutex(void) { return (SDL_Mutex *)&mutex_token; }
void SDL_LockMutex(SDL_Mutex *mutex) { port_audio_lock(); }
void SDL_UnlockMutex(SDL_Mutex *mutex) { port_audio_unlock(); }
void SDL_DestroyMutex(SDL_Mutex *mutex) {}
