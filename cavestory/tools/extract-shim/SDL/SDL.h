// The extractor's tool (cavestory/tools/extract.cpp) builds NXEngine's extract/ on the PC without SDL: its sources
// include this header for a few key names.
#pragma once
#include <stdint.h>
// extractfiles.cpp's CRC prompt: keys for Ignore, Ignore All, Stop (the tool always answers Stop)
enum { SDLK_ESCAPE = 27, SDLK_a = 'a', SDLK_i = 'i', SDLK_s = 's' };
