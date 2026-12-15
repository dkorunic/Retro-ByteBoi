// What the engine and game sources still use from SDL 1.2 once display.c, dsl.c and sdl_midi.c are replaced by
// port/: mouse grabbing in the menus, a quit and the reverb's mutex. None of it means anything here.
#pragma once
#include <stdint.h>

typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef struct SDL_Surface SDL_Surface; // menues.c declares display.c's surface, never uses it
typedef struct SDL_mutex SDL_mutex;

#define SDL_GRAB_QUERY -1
#define SDL_GRAB_OFF 0
#define SDL_GRAB_ON 1
#define SDL_INIT_VIDEO 0x20
#define SDL_WM_GrabInput(mode) SDL_GRAB_OFF
#define SDL_ShowCursor(toggle) 0
#define SDL_QuitSubSystem(flags) ((void)0)
#define SDL_Quit() ((void)0)
// The reverb runs in the mixer, which the audio lock (port/audio.c) already serialises with the game
#define SDL_CreateMutex() ((SDL_mutex *)0)
#define SDL_DestroyMutex(mutex) ((void)0)
#define SDL_mutexP(mutex) 0
#define SDL_mutexV(mutex) 0
