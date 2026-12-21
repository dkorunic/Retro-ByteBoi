// The part of SDL 1.2 NXEngine uses, on port.h (port/sdl.c, port/input.c): software surfaces of 8 bits (a palette)
// or 16 (the screen's RGB565, big-endian as the display takes it), blits with a colour key or a surface alpha, fills,
// clipping, SDL_LoadBMP of 1, 4 and 8-bit files, key events from the ByteBoi's buttons, one audio callback, ticks.
// No window, mouse, joystick or threads. SDL_DisplayFormat keeps a surface's format: 8-bit sheets stay 8-bit (half
// the memory of the screen's 16), blitted through their palette.
#pragma once
// SDL_stdinc.h's: NXEngine relies on them
#include <ctype.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef int16_t Sint16;
typedef int32_t Sint32;

#define SDL_INIT_AUDIO 0x10
#define SDL_INIT_VIDEO 0x20
int SDL_Init(Uint32 flags);
void SDL_Quit(void);
char *SDL_GetError(void);
char *SDL_getenv(const char *name);

// Video
#define SDL_SWSURFACE 0x00000000
#define SDL_HWSURFACE 0x00000001
#define SDL_SRCCOLORKEY 0x00001000
#define SDL_RLEACCEL 0x00004000
#define SDL_SRCALPHA 0x00010000
#define SDL_HWPALETTE 0x20000000
#define SDL_FULLSCREEN 0x80000000

typedef struct SDL_Rect
{
    Sint16 x, y;
    Uint16 w, h;
} SDL_Rect;
typedef struct SDL_Color
{
    Uint8 r, g, b, unused;
} SDL_Color;
typedef struct SDL_Palette
{
    int ncolors;
    SDL_Color *colors;
} SDL_Palette;
typedef struct SDL_PixelFormat
{
    SDL_Palette *palette;
    Uint8 BitsPerPixel, BytesPerPixel;
    Uint32 Rmask, Gmask, Bmask, Amask;
    Uint32 colorkey;
    Uint8 alpha;
    // port/sdl.c's: an 8-bit surface's palette as screen pixels, rebuilt after SDL_SetColors
    Uint16 lut[256];
    int lut_valid;
} SDL_PixelFormat;
typedef struct SDL_Surface
{
    Uint32 flags;
    SDL_PixelFormat *format;
    int w, h;
    Uint16 pitch;
    void *pixels;
    SDL_Rect clip_rect;
    int owns_pixels; // port/sdl.c's: the video surface's pixels are the platform's frame
} SDL_Surface;
typedef struct SDL_VideoInfo
{
    SDL_PixelFormat *vfmt;
} SDL_VideoInfo;

SDL_Surface *SDL_SetVideoMode(int width, int height, int bpp, Uint32 flags);
const SDL_VideoInfo *SDL_GetVideoInfo(void);
SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height, int depth, Uint32 Rmask, Uint32 Gmask,
                                  Uint32 Bmask, Uint32 Amask);
void SDL_FreeSurface(SDL_Surface *surface);
SDL_Surface *SDL_DisplayFormat(SDL_Surface *surface);
SDL_Surface *SDL_LoadBMP(const char *file);
int SDL_SetColors(SDL_Surface *surface, SDL_Color *colors, int firstcolor, int ncolors);
int SDL_SetColorKey(SDL_Surface *surface, Uint32 flag, Uint32 key);
int SDL_SetAlpha(SDL_Surface *surface, Uint32 flag, Uint8 alpha);
Uint32 SDL_MapRGB(const SDL_PixelFormat *format, Uint8 r, Uint8 g, Uint8 b);
void SDL_GetRGB(Uint32 pixel, const SDL_PixelFormat *format, Uint8 *r, Uint8 *g, Uint8 *b);
int SDL_BlitSurface(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect);
int SDL_FillRect(SDL_Surface *dst, SDL_Rect *dstrect, Uint32 color);
int SDL_SetClipRect(SDL_Surface *surface, const SDL_Rect *rect);
int SDL_Flip(SDL_Surface *screen);
void SDL_WM_SetCaption(const char *title, const char *icon);
int SDL_ShowCursor(int toggle);
void SDL_WarpMouse(Uint16 x, Uint16 y);
#define SDL_APPMOUSEFOCUS 0x01
#define SDL_APPINPUTFOCUS 0x02
#define SDL_APPACTIVE 0x04
Uint8 SDL_GetAppState(void);

// Events: keys only, SDL 1.2's key codes
typedef enum
{
    SDLK_UNKNOWN = 0, SDLK_BACKSPACE = 8, SDLK_TAB = 9, SDLK_RETURN = 13, SDLK_ESCAPE = 27, SDLK_SPACE = 32,
    SDLK_a = 'a', SDLK_c = 'c', SDLK_i = 'i', SDLK_q = 'q', SDLK_s = 's', SDLK_v = 'v', SDLK_w = 'w', SDLK_x = 'x',
    SDLK_z = 'z', SDLK_DELETE = 127,
    SDLK_UP = 273, SDLK_DOWN = 274, SDLK_RIGHT = 275, SDLK_LEFT = 276,
    SDLK_F1 = 282, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10, SDLK_F11, SDLK_F12,
    SDLK_RSHIFT = 303, SDLK_LSHIFT = 304,
    SDLK_LAST = 323
} SDLKey;
typedef enum { KMOD_NONE = 0 } SDLMod;
typedef struct SDL_keysym
{
    Uint8 scancode;
    SDLKey sym;
    SDLMod mod;
    Uint16 unicode;
} SDL_keysym;
#define SDL_KEYDOWN 2
#define SDL_KEYUP 3
#define SDL_QUIT 12
typedef struct SDL_KeyboardEvent
{
    Uint8 type, which, state;
    SDL_keysym keysym;
} SDL_KeyboardEvent;
typedef union SDL_Event
{
    Uint8 type;
    SDL_KeyboardEvent key;
} SDL_Event;
int SDL_PollEvent(SDL_Event *event);
char *SDL_GetKeyName(SDLKey key);

// Time
Uint32 SDL_GetTicks(void);
void SDL_Delay(Uint32 ms);

// Audio: one device, S16 stereo at PORT_AUDIO_RATE, its callback pulled by port_audio_mix
#define AUDIO_S16 0x8010
#define SDL_MIX_MAXVOLUME 128
typedef struct SDL_AudioSpec
{
    int freq;
    Uint16 format;
    Uint8 channels, silence;
    Uint16 samples, padding;
    Uint32 size;
    void (*callback)(void *userdata, Uint8 *stream, int len);
    void *userdata;
} SDL_AudioSpec;
int SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained);
void SDL_PauseAudio(int pause_on);
void SDL_CloseAudio(void);
void SDL_LockAudio(void);
void SDL_UnlockAudio(void);
void SDL_MixAudio(Uint8 *dst, const Uint8 *src, Uint32 len, int volume);

#ifdef __cplusplus
}
#endif
