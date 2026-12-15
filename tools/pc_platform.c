// PrBoom's platform layer (the I_* functions) for the PC tools, built with the same patched PrBoom sources as the
// firmware. It mirrors retro-go's prboom-go/main/main.c (screen setup, palette, sound-effect channels, MUS->MIDI->OPL
// music) without a display, audio device or real clock: time is virtual (pc_time_us), every main-loop pass runs one
// tic, and frames and input go through the hooks in pc_platform.h. So a run is the same every time.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <doomtype.h>
#include <doomstat.h>
#include <doomdef.h>
#include <d_main.h>
#include <d_event.h>
#include <g_game.h>
#include <i_system.h>
#include <i_video.h>
#include <i_sound.h>
#include <m_argv.h>
#include <s_sound.h>
#include <st_stuff.h>
#include <sounds.h>
#include <v_video.h>
#include <w_wad.h>
#include <z_zone.h>
#include <mus2mid.h>
#include <oplplayer.h>
#include <rg_system.h>

#include "pc_platform.h"

void (*pc_frame)(const uint8_t *pixels, const uint16_t *palette);
void (*pc_tic)(int tic);
int64_t pc_time_us;

#define AUDIO_SAMPLE_RATE 22050 // as main.c
#define AUDIO_BUFFER_LENGTH (AUDIO_SAMPLE_RATE / TICRATE + 1)
#define NUM_MIX_CHANNELS 8

int snd_card = 1, mus_card = 1;
int snd_samplerate = AUDIO_SAMPLE_RATE;
extern boolean singletics;

static byte *framebuffer;
static uint16_t palette[256];
static int tic;

typedef struct {
    uint16_t unused1, samplerate;
    uint32_t length; // main.c's (patch 30): DMX's 32-bit sample count
    byte samples[];
} PACKEDATTR doom_sfx_t; // main.c's (patch 28): read in place, at any byte in a .zip WAD's memory
// main.c's channels, single-threaded here: its main/sound task split (patch 30) has no counterpart
typedef struct { const doom_sfx_t *sfx; size_t pos, length; float factor; int starttic, id; unsigned gen; } channel_t;
static channel_t channels[NUM_MIX_CHANNELS];
#define SFX_RELEASE_MS 200 // main.c's (patch 27): a sound's lump locked while used, unlocked 200 ms after
static const doom_sfx_t *sfx[NUMSFX];
static int sfx_used[NUMSFX];
static const music_player_t *music_player = &opl_synth_player;
static int musicPlaying;
static const void *songs[8]; // registered songs; main.c returns the pointer as an int, which a 64-bit PC can't
static int16_t mixbuffer[AUDIO_BUFFER_LENGTH * 2];

void pc_key(int key, int down)
{
    event_t event = {0};
    event.type = down ? ev_keydown : ev_keyup;
    event.data1 = key;
    D_PostEvent(&event);
}

void pc_run(int argc, const char **argv)
{
    static const char *args[32];
    if (argc > 30)
        exit(2);
    args[0] = "doom";
    memcpy(args + 1, argv, argc * sizeof(*args));
    myargv = args;
    myargc = argc + 1;
    SCREENWIDTH = 320; // the ByteBoi's display, as main.c sets it from rg_display_get_width/height
    SCREENHEIGHT = 240;
    singletics = true;
    D_DoomMain();
    exit(1); // never returns
}

// retro-go, for lprintf.c and d_main.c
void rg_system_vlog(int level, const char *context, const char *format, va_list va)
{
    vprintf(format, va);
}

void rg_system_panic(const char *context, const char *message)
{
    fprintf(stderr, "PANIC in %s: %s\n", context, message);
    exit(1);
}

bool rg_extension_match(const char *filename, const char *extensions)
{
    const char *ext = strrchr(filename, '.');
    if (!ext)
        return false;
    size_t len = strlen(++ext);
    for (const char *p = extensions; *p; p += strcspn(p, " "), p += strspn(p, " "))
        if (strcspn(p, " ") == len && strncasecmp(p, ext, len) == 0)
            return true;
    return false;
}

bool rg_storage_unzip_file(const char *zip_path, const char *filter, void **data_ptr, size_t *data_len, int flags)
{
    return false; // shortcut: no .zip WADs on the PC, the tools use plain WADs
}

// Video
void I_StartFrame(void) {}
void I_UpdateNoBlit(void) {}
bool I_StartDisplay(void) { return true; }
void I_EndDisplay(void) {}

void I_FinishUpdate(void)
{
    if (pc_frame)
        pc_frame(framebuffer, palette);
}

void I_SetPalette(int pal)
{
    uint16_t *built = V_BuildPalette(pal, 16);
    memcpy(palette, built, sizeof(palette));
    Z_Free(built);
}

void I_InitGraphics(void)
{
    for (int i = 0; i < 3; i++)
    {
        screens[i].width = SCREENWIDTH;
        screens[i].height = SCREENHEIGHT;
        screens[i].byte_pitch = SCREENWIDTH;
    }
    framebuffer = calloc(SCREENWIDTH, SCREENHEIGHT);
    screens[0].data = framebuffer;
    screens[0].not_on_heap = true;
    screens[4].width = SCREENWIDTH;
    screens[4].height = (ST_SCALED_HEIGHT + 1);
    screens[4].byte_pitch = SCREENWIDTH;
}

// Time
int I_GetTimeMS(void) { return pc_time_us / 1000; }
int I_GetTime(void) { return pc_time_us * TICRATE / 1000000; }
void I_uSleep(unsigned long usecs) { pc_time_us += usecs; } // wipes wait for I_GetTime to move on
void I_SafeExit(int rc) { exit(rc); }
const char *I_DoomExeDir(void) { return "."; }

// Sound effects: channels as main.c, mixed once per tic to read the samples as the device does
void I_UpdateSoundParams(int handle, int volume, int seperation, int pitch) {}

static void release_sounds(int now)
{
    for (int i = 0; i < NUM_MIX_CHANNELS; i++)
        if (channels[i].sfx)
            sfx_used[channels[i].id] = now;
    for (int id = 1; id < NUMSFX; id++)
        if (sfx[id] && now - sfx_used[id] >= SFX_RELEASE_MS)
        {
            W_UnlockLumpNum(S_sfx[id].lumpnum);
            sfx[id] = NULL;
        }
}

static void stop_channel(channel_t *chan)
{
    if (chan->sfx)
        sfx_used[chan->id] = I_GetTimeMS();
    chan->sfx = NULL;
}

// Handles as main.c's (patch 33): the channel and its start count, so a stale one neither stops nor reports another
// sound; NULL once the sound it started has ended or been stopped
#define HANDLE_GENS 0xFFFFFF
static channel_t *handle_channel(int handle)
{
    if (handle < 0)
        return NULL;
    channel_t *chan = &channels[handle % NUM_MIX_CHANNELS];
    return (unsigned)handle / NUM_MIX_CHANNELS == (chan->gen & HANDLE_GENS) && chan->sfx ? chan : NULL;
}

int I_StartSound(int sfxid, int channel, int vol, int sep, int pitch, int priority)
{
    int oldest = gametic, slot = 0;
    if (sfxid < 1 || sfxid >= NUMSFX || S_sfx[sfxid].lumpnum == -1 ||
        W_LumpLength(S_sfx[sfxid].lumpnum) < (int)sizeof(doom_sfx_t))
        return -1;
    release_sounds(I_GetTimeMS());
    if (!sfx[sfxid])
        sfx[sfxid] = W_CacheLumpNum(S_sfx[sfxid].lumpnum);
    sfx_used[sfxid] = I_GetTimeMS();
    size_t room = W_LumpLength(S_sfx[sfxid].lumpnum) - sizeof(doom_sfx_t); // as main.c: at most what the lump holds
    if (!sfx[sfxid]->samplerate) // main.c's (patch 37): no rate, no end
        return -1;
    if (sfxid == sfx_sawup || sfxid == sfx_sawidl || sfxid == sfx_sawful
        || sfxid == sfx_sawhit || sfxid == sfx_stnmov || sfxid == sfx_pistol)
        for (int i = 0; i < NUM_MIX_CHANNELS; i++)
            if (channels[i].sfx && channels[i].id == sfxid)
                stop_channel(&channels[i]);
    for (int i = 0; i < NUM_MIX_CHANNELS; i++)
    {
        if (channels[i].sfx == NULL)
        {
            slot = i;
            break;
        }
        else if (channels[i].starttic < oldest)
        {
            slot = i;
            oldest = channels[i].starttic;
        }
    }
    stop_channel(&channels[slot]); // a stolen channel
    channels[slot].id = sfxid;
    channels[slot].factor = (float)sfx[sfxid]->samplerate / snd_samplerate;
    channels[slot].pos = 0;
    channels[slot].length = sfx[sfxid]->length < room ? sfx[sfxid]->length : room;
    channels[slot].starttic = gametic;
    channels[slot].sfx = sfx[sfxid]; // last, as main.c
    channels[slot].gen++;
    return (channels[slot].gen & HANDLE_GENS) * NUM_MIX_CHANNELS + slot;
}

void I_StopSound(int handle)
{
    channel_t *chan = handle_channel(handle);
    if (chan)
        stop_channel(chan);
}

bool I_SoundIsPlaying(int handle) { return handle_channel(handle) != NULL; } // as main.c

bool I_AnySoundStillPlaying(void)
{
    for (int i = 0; i < NUM_MIX_CHANNELS; i++)
        if (channels[i].sfx)
            return true;
    return false;
}

static void mix_tic(void)
{
    if (musicPlaying)
        music_player->render(mixbuffer, AUDIO_BUFFER_LENGTH);
    for (int n = 0; n < AUDIO_BUFFER_LENGTH; n++)
    {
        int total = 0;
        for (int i = 0; i < NUM_MIX_CHANNELS; i++)
        {
            if (!channels[i].sfx)
                continue;
            size_t pos = (size_t)(channels[i].pos++ * channels[i].factor);
            if (pos >= channels[i].length)
                channels[i].sfx = NULL;
            else
                total += channels[i].sfx->samples[pos] - 128; // patch 36: centred on 128, as main.c
        }
        mixbuffer[n * 2] += total;
    }
}

void I_InitSound(void)
{
    music_player->init(snd_samplerate);
    music_player->setvolume(snd_MusicVolume);
}

void I_ShutdownSound(void) { music_player->shutdown(); }

// Music: MUS converted to MIDI and played by the OPL emulator, as on the device
void I_PlaySong(int handle, int looping)
{
    music_player->play(songs[handle], looping);
    musicPlaying = 1;
}

void I_PauseSong(int handle) { music_player->pause(); musicPlaying = 0; }
void I_ResumeSong(int handle) { music_player->resume(); musicPlaying = 1; }
void I_StopSong(int handle) { music_player->stop(); musicPlaying = 0; }

void I_UnRegisterSong(int handle)
{
    music_player->unregistersong(songs[handle]);
    songs[handle] = NULL;
}

int I_RegisterSong(const void *data, size_t len)
{
    uint8_t *mid = NULL;
    size_t midlen;
    int handle = 1;
    while (songs[handle] && handle < 7)
        handle++;
    if (mus2mid(data, len, &mid, &midlen, 64) == 0)
        songs[handle] = music_player->registersong(mid, midlen);
    else
        songs[handle] = music_player->registersong(data, len);
    if (mid) // free() is PrBoom's Z_Free, which does arithmetic on NULL before checking (Freedoom's music is MIDI)
        free(mid);
    return songs[handle] ? handle : 0;
}

void I_SetMusicVolume(int volume) { music_player->setvolume(volume); }

// One tic per main-loop pass (singletics): the clock moves on to the next tic's start, the hooks post input. Once
// per gametic: D_Display's D_BuildNewTiccmds calls it again in the same pass.
void I_StartTic(void)
{
    static int last_gametic = -1;
    if (gametic == last_gametic)
        return;
    last_gametic = gametic;
    pc_time_us = ((int64_t)(I_GetTime() + 1) * 1000000 + TICRATE - 1) / TICRATE;
    mix_tic();
    if (pc_tic)
        pc_tic(tic);
    tic++;
}

void I_Init(void)
{
    snd_channels = NUM_MIX_CHANNELS;
    snd_samplerate = AUDIO_SAMPLE_RATE;
    snd_MusicVolume = 15;
    snd_SfxVolume = 15;
    usegamma = 0;
}
