// PrBoom's platform layer (the I_* functions) for the PC tools (smoke_test.c, demo.c): see pc_platform.c.
#pragma once
#include <stdint.h>

// Called at every frame the engine finishes (I_FinishUpdate): the 8-bit picture and its RGB565 palette.
extern void (*pc_frame)(const uint8_t *pixels, const uint16_t *palette);
// Called at the start of every tic (I_StartTic), with the tic's number: post input with pc_key, check, exit.
extern void (*pc_tic)(int tic);
// The virtual clock, in microseconds: one tic (1/35 s) per tic, plus every I_uSleep.
extern int64_t pc_time_us;

// Doom's key event for one of its key_* bindings (D_PostEvent: menu, automap, game, as a keyboard would).
void pc_key(int key, int down);

// Starts Doom (never returns) at 320x240 as on the ByteBoi, one tic per main-loop pass (-singletics behaviour, so a
// run doesn't depend on time), with these command-line arguments after "doom".
void pc_run(int argc, const char **argv) __attribute__((noreturn));
