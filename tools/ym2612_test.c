// tools/ym2612_test.sh: drives gwenesis's ym2612.c, stock or with patch 49 (-DPATCHED: synthesis replayed from the frame's
// write log, core 0's timer copy), with the same seeded register traffic; prints every status read and sample.
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include "ym2612.h"
#include "gwenesis_bus.h"
#define CAP 1100
int16_t gwenesis_ym2612_buffer[CAP];
int ym2612_index, ym2612_clock;
void *saveGwenesisStateOpenForRead(const char *n) { return 0; }
void *saveGwenesisStateOpenForWrite(const char *n) { return 0; }
int saveGwenesisStateGet(void *s, const char *t) { return 0; }
void saveGwenesisStateSet(void *s, const char *t, int v) {}
void saveGwenesisStateGetBuffer(void *s, const char *t, void *b, int l) {}
void saveGwenesisStateSetBuffer(void *s, const char *t, void *b, int l) {}
#ifdef PATCHED
static uint32_t logbuf[YM2612_LOG_MAX];
#endif
static uint32_t rnd = 12345;
static uint32_t r(void) { rnd = rnd * 1103515245 + 12345; return rnd >> 8; }
int main(int argc, char **argv)
{
    int frames = atoi(argv[1]);
    rnd = atoi(argv[2]);
#ifdef PATCHED
    ym2612_log = logbuf;
#endif
    YM2612Init(); YM2612Config(9); YM2612ResetChip();
    static const int regs[] = {0x24, 0x25, 0x26, 0x27, 0x27, 0x27, 0x28, 0x28, 0x2a, 0x2b, 0x22};
    const int frame_cycles = 262 * 3420; // NTSC; PAL's 313 lines exercise the clamp only in the patched build
    for (int f = 0; f < frames; f++)
    {
        ym2612_index = 0; ym2612_clock = 0;
        int t = 0;
        int n = r() % 400;
        for (int i = 0; i < n; i++)
        {
            t += r() % (frame_cycles / (n + 1) * 2 + 1);
            if (t > frame_cycles) t = frame_cycles;
            int k = r() % 10;
            if (k < 3)
                printf("R %d %u\n", f, YM2612Read(t));
            else
            {
                int port = (r() % 4 == 0) ? 2 : 0;
                int reg = (r() % 3) ? regs[r() % 11] : 0x30 + r() % 0x90;
                int v = r() & 0xff;
                if (reg == 0x27 && (r() & 1)) v = (v & 0xc0) | 0x0f | (r() & 0x30);
                YM2612Write(port, reg, t);
                YM2612Write(port + 1, v, t);
            }
        }
        ym2612_run(frame_cycles);
#ifdef PATCHED
        ym2612_synth_frame(ym2612_log, ym2612_log_count, ym2612_index, gwenesis_ym2612_buffer, CAP);
        ym2612_log_count = 0;
#endif
        printf("F %d %d\n", f, ym2612_index);
        for (int i = 0; i < ym2612_index; i++)
            printf("%d\n", gwenesis_ym2612_buffer[i]);
    }
    return 0;
}
