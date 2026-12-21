// Nuked OPL3's interface as id_sd.cpp uses it (it includes "opl3.h" from the include path: this one comes first), on
// DOSBox's OPL emulator from prboom-go (dbopl.c, Doom's and Duke's music): Nuked's chip is exact and slow (it
// synthesizes at the chip's 49716 Hz), dbopl renders at the output rate. Wolf3D uses OPL2's registers only.
#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct opl3_chip { int unused; } opl3_chip; // a token: the one chip is port/opl3.c's own
void OPL3_Reset(opl3_chip *chip, uint32_t samplerate);
void OPL3_WriteRegBuffered(opl3_chip *chip, uint16_t reg, uint8_t v);
void OPL3_GenerateStream(opl3_chip *chip, int16_t *sndptr, uint32_t numsamples); // numsamples stereo frames
#ifdef __cplusplus
}
#endif
