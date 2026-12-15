// Records demo.gif's frames (make_demo.sh): PrBoom with the ByteBoi's screen on the PC (pc_platform.c) playing one
// of the IWAD's demos (-playdemo) from its start for <seconds>, or to its end, where PrBoom exits (I_SafeExit: exit
// flushes the file; make_demo_gif.py checks it holds whole frames). Frames are taken at 20 FPS on the virtual clock, each as 320x240
// palette indexes plus its palette (256 x RGB, from the RGB565 the display is sent: the colours the ByteBoi shows).
//   demo <iwad> <demo lump> <seconds> <frames out>
#include <stdio.h>
#include <stdlib.h>

#include <doomstat.h>

#include "pc_platform.h"

#define FPS 20
static FILE *out;
static int64_t end_us, next_us;

static void frame(const uint8_t *pixels, const uint16_t *palette)
{
    if (pc_time_us >= end_us)
        exit(fclose(out) != 0);
    for (; next_us <= pc_time_us; next_us += 1000000 / FPS) // a frame per 1/20 s passed, the latest picture
    {
        uint8_t rgb[256 * 3];
        for (int i = 0; i < 256; i++)
        {
            int c = palette[i];
            rgb[i * 3] = (c >> 11) * 255 / 31;
            rgb[i * 3 + 1] = (c >> 5 & 63) * 255 / 63;
            rgb[i * 3 + 2] = (c & 31) * 255 / 31;
        }
        fwrite(pixels, SCREENWIDTH, SCREENHEIGHT, out);
        fwrite(rgb, sizeof(rgb), 1, out);
    }
}

int main(int argc, char **argv)
{
    if (argc != 5 || !(out = fopen(argv[4], "wb")))
    {
        fprintf(stderr, "usage: %s <iwad> <demo lump> <seconds> <frames out>\n", argv[0]);
        return 2;
    }
    end_us = atof(argv[3]) * 1000000;
    pc_frame = frame;
    const char *args[] = {"-iwad", argv[1], "-playdemo", argv[2]};
    pc_run(4, args);
    return 1; // PrBoom exits at the demo's end
}
