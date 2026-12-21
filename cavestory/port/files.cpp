// NXEngine's files: every one it opens goes through fileopen() (platform.cpp's, left out of the build) or
// SDL_LoadBMP (port/sdl.c), with a path relative to the game's folder ("data/Stage/...", "./pxt/fx01.pxt",
// "stage.dat"). Here that folder is the data directory; the settings and the save profiles go to the save directory.
// FatFs has no current directory and no "." entries: "./" prefixes are dropped.
#include <stdio.h>
#include <string.h>
#include "port.h"

int nx_main(int argc, char *argv[]); // main.cpp's main (patch 01)

static const char *data_dir = ".", *save_dir = ".";

// The save directory's: settings.dat and the profiles (profile.dat, profile2.dat ...)
static bool is_save(const char *name)
{
    size_t n = strlen(name);
    return !strcmp(name, "settings.dat") || (!strncmp(name, "profile", 7) && n > 11 && !strcmp(name + n - 4, ".dat"));
}

extern "C" const char *port_path(const char *name)
{
    static char path[512];
    if (name[0] == '/')
        return name;
    while (name[0] == '.' && name[1] == '/')
        name += 2;
    snprintf(path, sizeof(path), "%s/%s", is_save(name) ? save_dir : data_dir, name);
    return path;
}

FILE *fileopen(const char *fname, const char *mode)
{
    return fopen(port_path(fname), mode);
}

extern "C" int cavestory_main(const char *data, const char *saves)
{
    static char arg0[] = "cavestory";
    static char *argv[] = {arg0, NULL};
    data_dir = data, save_dir = saves;
    return nx_main(1, argv);
}
