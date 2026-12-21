// NXEngine's files: every one it opens goes through fileopen() (platform.cpp's, left out of the build) or
// SDL_LoadBMP (port/sdl.c), with a path relative to the game's folder ("data/Stage/...", "./pxt/fx01.pxt",
// "stage.dat"). Here that folder is the data directory; the settings and the save profiles go to the save directory.
// FatFs has no current directory and no "." or ".." entries: the path is resolved here ("./pxt/fx01.pxt",
// sprites.sif's "data/../endpic/pixel.bmp").
#include <stdio.h>
#include <string.h>
#include "port.h"

int nx_main(int argc, char *argv[]); // main.cpp's main (patch 01)

static const char *data_dir = ".", *save_dir = ".";

// The save directory's: settings.dat, the profiles (profile.dat, profile2.dat ...) and resume.dat (resume.cpp)
static bool is_save(const char *name)
{
    size_t n = strlen(name);
    return !strcmp(name, "settings.dat") || !strcmp(name, "resume.dat") ||
           (!strncmp(name, "profile", 7) && n >= 11 && !strcmp(name + n - 4, ".dat"));
}

// name without its "." components, each ".." taking the one before it away (none left to take: dropped)
static const char *resolved(const char *name)
{
    static char out[256];
    size_t n = 0;
    while (*name)
    {
        size_t len = strcspn(name, "/");
        if (len == 2 && name[0] == '.' && name[1] == '.')
        {
            while (n > 0 && out[--n] != '/')
                ;
        }
        else if (len && !(len == 1 && name[0] == '.') && n + (n > 0) + len < sizeof(out))
        {
            if (n > 0)
                out[n++] = '/';
            memcpy(out + n, name, len);
            n += len;
        }
        name += len + (name[len] == '/');
    }
    out[n] = 0;
    return out;
}

extern "C" const char *port_path(const char *name)
{
    static char path[512];
    if (name[0] == '/')
        return name;
    name = resolved(name);
    snprintf(path, sizeof(path), "%s/%s", is_save(name) ? save_dir : data_dir, name);
    return path;
}

FILE *fileopen(const char *fname, const char *mode)
{
    const char *path = port_path(fname);
    if (mode[0] == 'r' && is_save(resolved(fname)))
        port_save_recover(path); // a cut between a save's renames left only its .bak (patch 06)
    return fopen(path, mode);
}

extern "C" int cavestory_main(const char *data, const char *saves)
{
    static char arg0[] = "cavestory";
    static char *argv[] = {arg0, NULL};
    data_dir = data, save_dir = saves;
    return nx_main(1, argv);
}
