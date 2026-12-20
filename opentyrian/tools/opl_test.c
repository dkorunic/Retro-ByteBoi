// The OPL synth (opl.c) at the port's rate, PORT_AUDIO_RATE: every note with deep vibrato, each multiplier and
// block, through a second of samples. Built with UBSan by smoke_test.sh: at 11025 Hz a high note's phase step times
// the vibrato overflowed 32 bits (patch 03).
#include "opl.h"
#include "port.h"

int audioSampleRate = PORT_AUDIO_RATE;

int main(void)
{
    static Bit16s buf[PORT_AUDIO_RATE];
    adlib_init(PORT_AUDIO_RATE);
    adlib_write(0x01, 0x20); // waveform select on
    adlib_write(0xBD, 0xC0); // deep tremolo and vibrato
    for (int mult = 0; mult < 16; mult += 5)
        for (int block = 0; block < 8; block++)
        {
            for (int op = 0; op < 2; op++) // channel 0's modulator (0x00) and carrier (0x03)
            {
                adlib_write(0x20 + op * 3, 0xC0 | mult); // tremolo, vibrato, sustain, multiplier
                adlib_write(0x40 + op * 3, 0x00);        // loudest
                adlib_write(0x60 + op * 3, 0xF0);        // fastest attack
                adlib_write(0x80 + op * 3, 0x0F);
            }
            adlib_write(0xA0, 0xFF);                     // F-number 1023, the highest
            adlib_write(0xB0, 0x20 | block << 2 | 0x03); // key on
            adlib_getsample(buf, PORT_AUDIO_RATE);
            adlib_write(0xB0, 0x00);
        }
    return 0;
}
