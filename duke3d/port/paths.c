// The game opens its files by relative DOS-style paths ("duke3d.cfg", "game0.sav", "dir\\file"); ESP-IDF has no
// working directory. The link wraps the C library's file calls (-Wl,--wrap=..., WRAPPED_FILE_CALLS in
// port/port.cmake) with these: a relative path is taken under port_data_dir(), and backslashes become slashes.
// Absolute paths (retro-go's own) pass unchanged.
#include <dirent.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "port.h"

#define PORT_PATH_MAX 300

static const char *fix(const char *path, char *buf)
{
    if (!path || (path[0] == '/' && !strchr(path, '\\')))
        return path;
    while (path[0] == '.' && (path[1] == '/' || path[1] == '\\')) // FatFs on ESP-IDF knows no "." (FF_FS_RPATH 0)
        path += 2;
    if (path[0] == '.' && !path[1])
        path++;
    int n = path[0] == '/' ? 0 : snprintf(buf, PORT_PATH_MAX, path[0] ? "%s/" : "%s", port_data_dir());
    snprintf(buf + n, PORT_PATH_MAX - n, "%s", path);
    for (char *p = buf; *p; p++)
        if (*p == '\\')
            *p = '/';
    return buf;
}

int __real_open(const char *path, int flags, ...);
FILE *__real_fopen(const char *path, const char *mode);
int __real_access(const char *path, int amode);
int __real_stat(const char *path, struct stat *st);
int __real_unlink(const char *path);
int __real_remove(const char *path);
int __real_rename(const char *from, const char *to);
int __real_mkdir(const char *path, mode_t mode);
DIR *__real_opendir(const char *path);

int __wrap_open(const char *path, int flags, ...)
{
    char buf[PORT_PATH_MAX];
    va_list ap;
    va_start(ap, flags);
    int mode = (flags & O_CREAT) ? va_arg(ap, int) : 0;
    va_end(ap);
    return __real_open(fix(path, buf), flags, mode);
}

FILE *__wrap_fopen(const char *path, const char *mode)
{
    char buf[PORT_PATH_MAX];
    return __real_fopen(fix(path, buf), mode);
}

int __wrap_access(const char *path, int amode)
{
    char buf[PORT_PATH_MAX];
    return __real_access(fix(path, buf), amode);
}

int __wrap_stat(const char *path, struct stat *st)
{
    char buf[PORT_PATH_MAX];
    return __real_stat(fix(path, buf), st);
}

int __wrap_unlink(const char *path)
{
    char buf[PORT_PATH_MAX];
    return __real_unlink(fix(path, buf));
}

int __wrap_remove(const char *path)
{
    char buf[PORT_PATH_MAX];
    return __real_remove(fix(path, buf));
}

int __wrap_rename(const char *from, const char *to)
{
    char buf1[PORT_PATH_MAX], buf2[PORT_PATH_MAX];
    return __real_rename(fix(from, buf1), fix(to, buf2));
}

int __wrap_mkdir(const char *path, mode_t mode)
{
    char buf[PORT_PATH_MAX];
    return __real_mkdir(fix(path, buf), mode);
}

DIR *__wrap_opendir(const char *path)
{
    char buf[PORT_PATH_MAX];
    return __real_opendir(fix(path, buf));
}
