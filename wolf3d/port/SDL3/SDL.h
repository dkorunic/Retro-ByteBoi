// The part of SDL3 that Wolf4SDL (Intenseflow) uses, served by port/sdl.c on port.h: surfaces of 8-bit pixels, the
// window's own format among them (SDL_PIXELFORMAT_PORT_SCREEN: 8-bit too, a blit into it takes the source's
// palette, as an RGB surface takes its colours), the frame shown through SDL_UpdateTexture, events from the ByteBoi's
// buttons, the audio stream pulled by port_audio_mix, the game's mutex as port_audio_lock. No window, renderer, mouse
// or joystick: those calls report nothing there. Values are SDL3's where the game might depend on them (keycodes).
#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SDLCALL
typedef uint8_t Uint8;
typedef int8_t Sint8;
typedef uint16_t Uint16;
typedef int16_t Sint16;
typedef uint32_t Uint32;
typedef int32_t Sint32;
typedef uint64_t Uint64;
typedef int64_t Sint64;
#define SDL_MIN_SINT16 ((Sint16)0x8000)
#define SDL_MAX_SINT16 ((Sint16)0x7FFF)
#define SDL_min(x, y) (((x) < (y)) ? (x) : (y))
#define SDL_max(x, y) (((x) > (y)) ? (x) : (y))
#define SDL_clamp(x, a, b) (((x) < (a)) ? (a) : (((x) > (b)) ? (b) : (x)))
#define SDL_zero(x) memset(&(x), 0, sizeof(x))
#define SDL_free free
#define SDL_strdup strdup

// Init, errors, hints
#define SDL_INIT_AUDIO 0x10u
#define SDL_INIT_VIDEO 0x20u
#define SDL_INIT_JOYSTICK 0x200u
#define SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES "SDL_AUDIO_DEVICE_SAMPLE_FRAMES"
bool SDL_Init(Uint32 flags);
void SDL_Quit(void);
const char *SDL_GetError(void);
bool SDL_SetHint(const char *name, const char *value);
char *SDL_GetPrefPath(const char *org, const char *app);
const char *SDL_GetBasePath(void);
#define SDL_MESSAGEBOX_ERROR 0x10u
bool SDL_ShowSimpleMessageBox(Uint32 flags, const char *title, const char *message, void *window);

// Time
Uint64 SDL_GetTicks(void);
void SDL_Delay(Uint32 ms);

// Pixels and surfaces
typedef struct SDL_Color { Uint8 r, g, b, a; } SDL_Color;
typedef struct SDL_Rect { int x, y, w, h; } SDL_Rect;
typedef struct SDL_Palette { int ncolors; SDL_Color *colors; Uint32 version; int refcount; } SDL_Palette;
typedef enum SDL_PixelFormat {
    SDL_PIXELFORMAT_UNKNOWN = 0,
    SDL_PIXELFORMAT_INDEX8 = 0x13000801u,
    SDL_PIXELFORMAT_PORT_SCREEN = 0x13000802u, // ours: the window's 8-bit format
} SDL_PixelFormat;
#define SDL_BYTESPERPIXEL(format) 1
#define SDL_BITSPERPIXEL(format) 8
typedef struct SDL_Surface {
    Uint32 flags;
    SDL_PixelFormat format;
    int w, h;
    int pitch;
    void *pixels;
    int refcount;
    void *reserved;
    SDL_Color colors[256]; // ours: its palette
} SDL_Surface;
#define SDL_MUSTLOCK(s) false
SDL_Surface *SDL_CreateSurface(int width, int height, SDL_PixelFormat format);
void SDL_DestroySurface(SDL_Surface *surface);
bool SDL_LockSurface(SDL_Surface *surface);
void SDL_UnlockSurface(SDL_Surface *surface);
SDL_Palette *SDL_CreatePalette(int ncolors);
bool SDL_SetPaletteColors(SDL_Palette *palette, const SDL_Color *colors, int firstcolor, int ncolors);
void SDL_DestroyPalette(SDL_Palette *palette);
bool SDL_SetSurfacePalette(SDL_Surface *surface, SDL_Palette *palette);
bool SDL_FillSurfaceRect(SDL_Surface *dst, const SDL_Rect *rect, Uint32 color);
bool SDL_BlitSurface(SDL_Surface *src, const SDL_Rect *srcrect, SDL_Surface *dst, const SDL_Rect *dstrect);
Uint32 SDL_MapSurfaceRGB(SDL_Surface *surface, Uint8 r, Uint8 g, Uint8 b);
bool SDL_SaveBMP(SDL_Surface *surface, const char *file);

// Window, renderer, texture: the frame goes to port_present
typedef struct SDL_Window SDL_Window;
typedef struct SDL_Renderer SDL_Renderer;
typedef struct SDL_Texture SDL_Texture;
typedef Uint32 SDL_WindowID;
typedef Uint64 SDL_WindowFlags;
#define SDL_WINDOW_FULLSCREEN 0x1u
#define SDL_WINDOW_RESIZABLE 0x20u
#define SDL_WINDOW_HIGH_PIXEL_DENSITY 0x2000u
typedef enum { SDL_TEXTUREACCESS_STATIC, SDL_TEXTUREACCESS_STREAMING } SDL_TextureAccess;
typedef enum { SDL_SCALEMODE_NEAREST, SDL_SCALEMODE_LINEAR } SDL_ScaleMode;
typedef enum { SDL_LOGICAL_PRESENTATION_DISABLED, SDL_LOGICAL_PRESENTATION_STRETCH, SDL_LOGICAL_PRESENTATION_LETTERBOX } SDL_RendererLogicalPresentation;
SDL_Window *SDL_CreateWindow(const char *title, int w, int h, SDL_WindowFlags flags);
void SDL_DestroyWindow(SDL_Window *window);
bool SDL_SetWindowMinimumSize(SDL_Window *window, int w, int h);
SDL_PixelFormat SDL_GetWindowPixelFormat(SDL_Window *window);
bool SDL_GetWindowSize(SDL_Window *window, int *w, int *h);
bool SDL_SetWindowSize(SDL_Window *window, int w, int h);
bool SDL_SetWindowFullscreen(SDL_Window *window, bool fullscreen);
bool SDL_SyncWindow(SDL_Window *window);
SDL_WindowID SDL_GetWindowID(SDL_Window *window);
SDL_Renderer *SDL_CreateRenderer(SDL_Window *window, const char *name);
void SDL_DestroyRenderer(SDL_Renderer *renderer);
bool SDL_SetRenderVSync(SDL_Renderer *renderer, int vsync);
bool SDL_SetRenderLogicalPresentation(SDL_Renderer *renderer, int w, int h, SDL_RendererLogicalPresentation mode);
SDL_Texture *SDL_CreateTexture(SDL_Renderer *renderer, SDL_PixelFormat format, SDL_TextureAccess access, int w, int h);
void SDL_DestroyTexture(SDL_Texture *texture);
bool SDL_SetTextureScaleMode(SDL_Texture *texture, SDL_ScaleMode mode);
bool SDL_UpdateTexture(SDL_Texture *texture, const SDL_Rect *rect, const void *pixels, int pitch);
bool SDL_RenderClear(SDL_Renderer *renderer);
bool SDL_RenderTexture(SDL_Renderer *renderer, SDL_Texture *texture, const void *srcrect, const void *dstrect);
bool SDL_RenderPresent(SDL_Renderer *renderer);

// Keyboard (SDL3's keycodes)
typedef Uint32 SDL_Keycode;
typedef Uint16 SDL_Keymod;
typedef enum SDL_Scancode { SDL_SCANCODE_UNKNOWN = 0, SDL_SCANCODE_RETURN = 40, SDL_SCANCODE_KP_ENTER = 88 } SDL_Scancode;
#define SDL_KMOD_NONE 0x0000u
#define SDL_KMOD_LSHIFT 0x0001u
#define SDL_KMOD_RSHIFT 0x0002u
#define SDL_KMOD_LALT 0x0100u
#define SDL_KMOD_RALT 0x0200u
#define SDL_KMOD_LGUI 0x0400u
#define SDL_KMOD_RGUI 0x0800u
#define SDL_KMOD_NUM 0x1000u
#define SDL_KMOD_CAPS 0x2000u
#define SDL_KMOD_SHIFT (SDL_KMOD_LSHIFT | SDL_KMOD_RSHIFT)
SDL_Keymod SDL_GetModState(void);
#define SDLK_RETURN 0x0000000du
#define SDLK_ESCAPE 0x0000001bu
#define SDLK_BACKSPACE 0x00000008u
#define SDLK_TAB 0x00000009u
#define SDLK_SPACE 0x00000020u
#define SDLK_EXCLAIM 0x00000021u
#define SDLK_DBLAPOSTROPHE 0x00000022u
#define SDLK_HASH 0x00000023u
#define SDLK_DOLLAR 0x00000024u
#define SDLK_AMPERSAND 0x00000026u
#define SDLK_APOSTROPHE 0x00000027u
#define SDLK_LEFTPAREN 0x00000028u
#define SDLK_RIGHTPAREN 0x00000029u
#define SDLK_ASTERISK 0x0000002au
#define SDLK_PLUS 0x0000002bu
#define SDLK_COMMA 0x0000002cu
#define SDLK_MINUS 0x0000002du
#define SDLK_PERIOD 0x0000002eu
#define SDLK_SLASH 0x0000002fu
#define SDLK_0 0x00000030u
#define SDLK_1 0x00000031u
#define SDLK_2 0x00000032u
#define SDLK_3 0x00000033u
#define SDLK_4 0x00000034u
#define SDLK_5 0x00000035u
#define SDLK_6 0x00000036u
#define SDLK_7 0x00000037u
#define SDLK_8 0x00000038u
#define SDLK_9 0x00000039u
#define SDLK_COLON 0x0000003au
#define SDLK_SEMICOLON 0x0000003bu
#define SDLK_LESS 0x0000003cu
#define SDLK_EQUALS 0x0000003du
#define SDLK_GREATER 0x0000003eu
#define SDLK_QUESTION 0x0000003fu
#define SDLK_AT 0x00000040u
#define SDLK_LEFTBRACKET 0x0000005bu
#define SDLK_BACKSLASH 0x0000005cu
#define SDLK_RIGHTBRACKET 0x0000005du
#define SDLK_A 0x00000061u
#define SDLK_B 0x00000062u
#define SDLK_C 0x00000063u
#define SDLK_D 0x00000064u
#define SDLK_E 0x00000065u
#define SDLK_F 0x00000066u
#define SDLK_G 0x00000067u
#define SDLK_H 0x00000068u
#define SDLK_I 0x00000069u
#define SDLK_J 0x0000006au
#define SDLK_K 0x0000006bu
#define SDLK_L 0x0000006cu
#define SDLK_M 0x0000006du
#define SDLK_N 0x0000006eu
#define SDLK_O 0x0000006fu
#define SDLK_P 0x00000070u
#define SDLK_Q 0x00000071u
#define SDLK_R 0x00000072u
#define SDLK_S 0x00000073u
#define SDLK_T 0x00000074u
#define SDLK_U 0x00000075u
#define SDLK_V 0x00000076u
#define SDLK_W 0x00000077u
#define SDLK_X 0x00000078u
#define SDLK_Y 0x00000079u
#define SDLK_Z 0x0000007au
#define SDLK_DELETE 0x0000007fu
#define SDLK_CAPSLOCK 0x40000039u
#define SDLK_F1 0x4000003au
#define SDLK_F2 0x4000003bu
#define SDLK_F3 0x4000003cu
#define SDLK_F4 0x4000003du
#define SDLK_F5 0x4000003eu
#define SDLK_F6 0x4000003fu
#define SDLK_F7 0x40000040u
#define SDLK_F8 0x40000041u
#define SDLK_F9 0x40000042u
#define SDLK_F10 0x40000043u
#define SDLK_F11 0x40000044u
#define SDLK_F12 0x40000045u
#define SDLK_PRINTSCREEN 0x40000046u
#define SDLK_SCROLLLOCK 0x40000047u
#define SDLK_PAUSE 0x40000048u
#define SDLK_INSERT 0x40000049u
#define SDLK_HOME 0x4000004au
#define SDLK_PAGEUP 0x4000004bu
#define SDLK_END 0x4000004du
#define SDLK_PAGEDOWN 0x4000004eu
#define SDLK_RIGHT 0x4000004fu
#define SDLK_LEFT 0x40000050u
#define SDLK_DOWN 0x40000051u
#define SDLK_UP 0x40000052u
#define SDLK_NUMLOCKCLEAR 0x40000053u
#define SDLK_KP_ENTER 0x40000058u
#define SDLK_KP_2 0x4000005au
#define SDLK_KP_4 0x4000005cu
#define SDLK_KP_5 0x4000005du
#define SDLK_KP_6 0x4000005eu
#define SDLK_KP_8 0x40000060u
#define SDLK_F13 0x40000068u
#define SDLK_F14 0x40000069u
#define SDLK_F15 0x4000006au
#define SDLK_F16 0x4000006bu
#define SDLK_F17 0x4000006cu
#define SDLK_F18 0x4000006du
#define SDLK_F19 0x4000006eu
#define SDLK_LCTRL 0x400000e0u
#define SDLK_LSHIFT 0x400000e1u
#define SDLK_LALT 0x400000e2u
#define SDLK_LGUI 0x400000e3u
#define SDLK_RCTRL 0x400000e4u
#define SDLK_RSHIFT 0x400000e5u
#define SDLK_RALT 0x400000e6u
#define SDLK_RGUI 0x400000e7u

// Events: keys only (port/input.c); the rest are named so the game compiles
typedef enum SDL_EventType {
    SDL_EVENT_QUIT = 0x100,
    SDL_EVENT_WINDOW_FIRST = 0x202,
    SDL_EVENT_WINDOW_MINIMIZED = 0x209,
    SDL_EVENT_WINDOW_MAXIMIZED,
    SDL_EVENT_WINDOW_RESTORED,
    SDL_EVENT_WINDOW_RESIZED = 0x206,
    SDL_EVENT_WINDOW_FOCUS_GAINED = 0x20E,
    SDL_EVENT_WINDOW_FOCUS_LOST,
    SDL_EVENT_WINDOW_LAST = 0x21A,
    SDL_EVENT_KEY_DOWN = 0x300,
    SDL_EVENT_KEY_UP,
    SDL_EVENT_MOUSE_BUTTON_DOWN = 0x401,
    SDL_EVENT_MOUSE_BUTTON_UP,
    SDL_EVENT_MOUSE_WHEEL,
} SDL_EventType;
typedef struct SDL_KeyboardEvent {
    Uint32 type, reserved;
    Uint64 timestamp;
    SDL_WindowID windowID;
    Uint32 which;
    SDL_Scancode scancode;
    SDL_Keycode key;
    SDL_Keymod mod;
    Uint16 raw;
    bool down, repeat;
} SDL_KeyboardEvent;
typedef struct { Uint32 type, reserved; Uint64 timestamp; SDL_WindowID windowID; Uint32 which; Uint8 button; } SDL_MouseButtonEvent;
typedef struct { Uint32 type, reserved; Uint64 timestamp; SDL_WindowID windowID; Uint32 which; float x, y; } SDL_MouseWheelEvent;
typedef struct { Uint32 type, reserved; Uint64 timestamp; SDL_WindowID windowID; Sint32 data1, data2; } SDL_WindowEvent;
typedef union SDL_Event {
    Uint32 type;
    SDL_KeyboardEvent key;
    SDL_MouseButtonEvent button;
    SDL_MouseWheelEvent wheel;
    SDL_WindowEvent window;
    Uint8 padding[128];
} SDL_Event;
bool SDL_PollEvent(SDL_Event *event);
bool SDL_WaitEvent(SDL_Event *event);
bool SDL_PushEvent(SDL_Event *event);

// Mouse and joystick: none
#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON_MASK(x) (1u << ((x) - 1))
Uint32 SDL_GetRelativeMouseState(float *x, float *y);
bool SDL_SetWindowRelativeMouseMode(SDL_Window *window, bool enabled);
void SDL_WarpMouseInWindow(SDL_Window *window, float x, float y);
typedef struct SDL_Joystick SDL_Joystick;
typedef Uint32 SDL_JoystickID;
#define SDL_HAT_UP 0x01
#define SDL_HAT_RIGHT 0x02
#define SDL_HAT_DOWN 0x04
#define SDL_HAT_LEFT 0x08
SDL_JoystickID *SDL_GetJoysticks(int *count);
SDL_Joystick *SDL_OpenJoystick(SDL_JoystickID id);
void SDL_CloseJoystick(SDL_Joystick *joystick);
int SDL_GetNumJoystickButtons(SDL_Joystick *joystick);
int SDL_GetNumJoystickHats(SDL_Joystick *joystick);
Sint16 SDL_GetJoystickAxis(SDL_Joystick *joystick, int axis);
Uint8 SDL_GetJoystickHat(SDL_Joystick *joystick, int hat);
bool SDL_GetJoystickButton(SDL_Joystick *joystick, int button);
void SDL_UpdateJoysticks(void);
void SDL_SetJoystickEventsEnabled(bool enabled);

// Audio: one stream, its callback run by port_audio_mix
typedef enum SDL_AudioFormat { SDL_AUDIO_U8 = 0x0008u, SDL_AUDIO_S16 = 0x8010u } SDL_AudioFormat;
typedef struct SDL_AudioSpec { SDL_AudioFormat format; int channels; int freq; } SDL_AudioSpec;
typedef Uint32 SDL_AudioDeviceID;
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK ((SDL_AudioDeviceID)0xFFFFFFFFu)
typedef struct SDL_AudioStream SDL_AudioStream;
typedef void(SDLCALL *SDL_AudioStreamCallback)(void *userdata, SDL_AudioStream *stream, int additional_amount,
                                               int total_amount);
SDL_AudioStream *SDL_OpenAudioDeviceStream(SDL_AudioDeviceID devid, const SDL_AudioSpec *spec,
                                           SDL_AudioStreamCallback callback, void *userdata);
bool SDL_ResumeAudioStreamDevice(SDL_AudioStream *stream);
bool SDL_PutAudioStreamData(SDL_AudioStream *stream, const void *buf, int len);
void SDL_DestroyAudioStream(SDL_AudioStream *stream);

// Mutexes: the game's one (its audio's) is port_audio_lock
typedef struct SDL_Mutex SDL_Mutex;
SDL_Mutex *SDL_CreateMutex(void);
void SDL_LockMutex(SDL_Mutex *mutex);
void SDL_UnlockMutex(SDL_Mutex *mutex);
void SDL_DestroyMutex(SDL_Mutex *mutex);

#ifdef __cplusplus
}
#endif
