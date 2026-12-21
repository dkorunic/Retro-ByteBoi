// port/opl3.h on dbopl: the output, mono, doubled to both channels and clipped, as prboom-go's opl.c does
#include <string.h>
#include "dbopl.h"
#include "opl3.h"

static Chip chip; // the game has one (id_sd.cpp's oplChip)

void OPL3_Reset(opl3_chip *unused, uint32_t samplerate)
{
    static int tables;
    if (!tables)
        DBOPL_InitTables(), tables = 1;
    memset(&chip, 0, sizeof(chip));
    Chip__Chip(&chip);
    Chip__Setup(&chip, samplerate);
}

void OPL3_WriteRegBuffered(opl3_chip *unused, uint16_t reg, uint8_t v) { Chip__WriteReg(&chip, reg, v); }

void OPL3_GenerateStream(opl3_chip *unused, int16_t *out, uint32_t frames)
{
    static Bit32s block[256]; // static: the sound task's stack is small
    while (frames)
    {
        uint32_t n = frames < 256 ? frames : 256;
        Chip__GenerateBlock2(&chip, n, block);
        for (uint32_t i = 0; i < n; i++)
        {
            Bit32s v = block[i] > 32767 ? 32767 : block[i] < -32768 ? -32768 : block[i];
            out[2 * i] = out[2 * i + 1] = (int16_t)v;
        }
        out += 2 * n, frames -= n;
    }
}
