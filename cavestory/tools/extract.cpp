// NXEngine's extractor as a PC tool (cavestory/tools/make_data.sh): the music, PixTone sounds, credits pictures,
// wavetable and stage table copied out of the freeware's Doukutsu.exe, into the folder holding it, as NXEngine does
// at its first start. The device leaves extract/ out: the data bundle carries what this writes.
//   extract <folder with Doukutsu.exe>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <SDL/SDL.h>
#include "graphics/safemode.h"

bool extract_pxt(FILE *fp);
bool extract_files(FILE *exefp);
bool extract_stages(FILE *exefp);

// safemode's screen as lines on stderr; a prompt (a file failing its CRC) answered Stop
bool safemode::init() { return 0; }
void safemode::close() {}
void safemode::moveto(int) {}
void safemode::clear() {}
void safemode::clearstatus() {}
int safemode::run_until_key(bool) { return SDLK_s; }
bool safemode::print(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    return 0;
}
void safemode::status(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

// platform.cpp's and debug.cpp's, which bring SDL with them
FILE *fileopen(const char *fname, const char *mode) { return fopen(fname, mode); }
void stat(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}
void staterr(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
}

int main(int argc, char **argv)
{
    if (argc != 2 || chdir(argv[1]) != 0)
    {
        fprintf(stderr, "usage: %s <folder with Doukutsu.exe>\n", argv[0]);
        return 2;
    }
    FILE *fp = fopen("Doukutsu.exe", "rb");
    if (!fp)
    {
        fprintf(stderr, "no Doukutsu.exe in %s\n", argv[1]);
        return 1;
    }
    // Each returns true on an error
    bool failed = extract_pxt(fp) || extract_files(fp) || extract_stages(fp);
    fclose(fp);
    return failed ? 1 : 0;
}
