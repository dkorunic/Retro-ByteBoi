// Celeste's music (upstream's mus*.ogg) as the device streams it: raw signed 16-bit little-endian mono at 22050 Hz,
// no header. Host tool only (make_data.sh builds it with stb_vorbis): the device has no Ogg decoder.
//   ogg2pcm <in.ogg> <out.pcm>
#include <stdio.h>
#include <stdlib.h>

int stb_vorbis_decode_filename(const char *filename, int *channels, int *sample_rate, short **output);

int main(int argc, char **argv)
{
    if (argc != 3)
    {
        fprintf(stderr, "usage: %s <in.ogg> <out.pcm>\n", argv[0]);
        return 2;
    }
    int channels, rate;
    short *samples;
    int n = stb_vorbis_decode_filename(argv[1], &channels, &rate, &samples);
    if (n < 0)
    {
        fprintf(stderr, "%s: not an Ogg Vorbis file\n", argv[1]);
        return 1;
    }
    if (channels != 1 || rate != 22050) // the port's rate: no resampling or mixing down here
    {
        fprintf(stderr, "%s: %d channels at %d Hz, not mono at 22050\n", argv[1], channels, rate);
        return 1;
    }
    FILE *out = fopen(argv[2], "wb");
    if (!out)
    {
        perror(argv[2]);
        return 1;
    }
    for (int i = 0; i < n; i++) // little-endian whatever the host
    {
        unsigned char b[2] = {(unsigned char)samples[i], (unsigned char)((unsigned short)samples[i] >> 8)};
        fwrite(b, 1, 2, out);
    }
    free(samples);
    int failed = ferror(out);
    if (fclose(out) != 0 || failed)
    {
        perror(argv[2]);
        return 1;
    }
    return 0;
}
