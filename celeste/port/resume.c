// A game in progress kept across a power-off, as Doom's, Duke's and Tyrian's: at the power-off (port_game_loop, after
// a frame) ccleste's whole state (Celeste_P8_save_state: its globals), the camera, the music asked for and the frame
// as shown go to resume.sav in the save directory (port_save_create/commit: power-safe). The next start loads it
// after Celeste_P8_init and shows that frame first: the game goes on from where it was. The file is removed before
// it's used: once, and a crash while loading starts afresh the time after. The state holds a pointer (a message's
// text), so a file from another build is refused: its version word is the build's (port_build_id) and the state's
// size.
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "celeste.h"
#include "port.h"

#define MAGIC 0x53524343 // "CCRS"

typedef struct
{
    uint32_t magic, version, state_size;
    int32_t music, camera_x, camera_y;
} header_t;

static char save_dir[400], path[440];

static uint32_t version(void)
{
    uint32_t h = 2166136261u; // FNV-1a
    for (const char *p = port_build_id(); *p; p++)
        h = (h ^ (uint8_t)*p) * 16777619u;
    return h ^ (uint32_t)Celeste_P8_get_state_size();
}

bool port_game_in_progress(void)
{
    return *path && Celeste_P8_in_game();
}

bool port_resume_store(void)
{
    size_t size = Celeste_P8_get_state_size();
    void *state = malloc(size);
    if (!state)
        return false;
    Celeste_P8_save_state(state);
    header_t h = {MAGIC, version(), size, audio_music_now(), 0, 0};
    platform_camera(&h.camera_x, &h.camera_y, false);
    mkdir(save_dir, 0777); // made once; there already afterwards
    FILE *f = port_save_create(path);
    bool ok = f && fwrite(&h, sizeof(h), 1, f) == 1 && fwrite(state, size, 1, f) == 1 &&
              fwrite(port_framebuffer(), PORT_WIDTH * PORT_HEIGHT, 1, f) == 1;
    ok = f && port_save_commit(f, path, ok) && ok;
    free(state);
    printf("Resume: %s\n", ok ? "stored" : "failed to store");
    return ok;
}

bool resume_take(const char *dir)
{
    snprintf(save_dir, sizeof(save_dir), "%s", dir);
    snprintf(path, sizeof(path), "%s/resume.sav", save_dir);
    port_save_recover(path);
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    size_t size = Celeste_P8_get_state_size(), total = sizeof(header_t) + size + PORT_WIDTH * PORT_HEIGHT;
    uint8_t *file = malloc(total + 1);
    size_t got = file ? fread(file, 1, total + 1, f) : 0;
    fclose(f);
    remove(path); // once
    header_t h;
    if (file && got == total)
        memcpy(&h, file, sizeof(h));
    if (!file || got != total || h.magic != MAGIC || h.version != version() || h.state_size != size)
    {
        printf("Resume: refused %s (another build's, or damaged)\n", path);
        free(file);
        return false;
    }
    Celeste_P8_load_state(file + sizeof(h));
    memcpy(port_framebuffer(), file + sizeof(h) + size, PORT_WIDTH * PORT_HEIGHT);
    platform_camera(&h.camera_x, &h.camera_y, true);
    audio_music(h.music, 0); // -1 too: Celeste_P8_init's title asked for its own
    free(file);
    printf("Resume: loaded\n");
    return true;
}
