// A user file (userFileOpen "w", file.c with patch 02) whose writing failed part way: fileClose leaves the old file
// as it was and no .tmp. The game sets File.error at a failed operation and skips every one after it, then closes:
// the half-written file was put in place. Usage: file_test <empty dir>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "file.h"

char *SDL_GetBasePath(void) { return NULL; } // port/sdl.c's: XDG_CONFIG_HOME's directory

static void write_user_file(const char *text, bool fail)
{
    File f = userFileOpen("test.cfg", "wb");
    assert(!f.error);
    fileWrite(&f, text, strlen(text));
    if (fail)
        f.error = true; // as a failed write, seek or flush leaves it
    fileClose(&f);
}

int main(int argc, char **argv)
{
    assert(argc == 2 && setenv("XDG_CONFIG_HOME", argv[1], 1) == 0);
    write_user_file("old", false);
    write_user_file("new", true);
    char text[8] = "";
    File f = userFileOpen("test.cfg", "rb");
    assert(!f.error);
    fileReadAtMost(&f, text, sizeof(text) - 1);
    fileClose(&f);
    char tmp[4096];
    snprintf(tmp, sizeof(tmp), "%s/opentyrian/test.cfg.tmp", argv[1]);
    if (strcmp(text, "old") != 0 || access(tmp, F_OK) == 0)
    {
        fprintf(stderr, "file_test: after a failed write the file holds \"%s\"%s\n", text,
                access(tmp, F_OK) == 0 ? ", a .tmp left" : "");
        return 1;
    }
    return 0;
}
