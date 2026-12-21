// Celeste's sound, as sdl12main.c's SDL_mixer use: the sound effects (snd*.wav, 22050 Hz mono 16-bit) read into memory
// at start and mixed on 8 channels (SDL_mixer's default: a sound with every channel busy isn't played), the music
// (mus*.pcm: make_data.sh's conversion of upstream's Ogg files, raw 16-bit at 22050 Hz) streamed from the card,
// looped, music(index, fade)'s fades in and out, everything held while paused. The game thread only changes the
// requests, under port_audio_lock; the platform's sound thread opens and reads the music file in port_audio_mix,
// outside the lock: a slow card makes the sound late (the output then drops out), never the game.
#include <stdlib.h>
#include <string.h>
#include "port.h"

#define CHANNELS 8
#define SOUNDS 64

typedef struct { int16_t *samples; int length; } sound_t;
static sound_t sounds[SOUNDS];
static struct { const sound_t *sound; int pos; } channels[CHANNELS];
static bool paused;
static char music_dir[400];

// The music asked for (the game thread, under the lock): a file, -1 for none; a request is new when gen changes
static int music_want = -1, music_fade_ms;
static unsigned music_gen;
// The music playing (the sound thread's own): its file, request, volume (1 << 16 is full) and its step a sample
static FILE *music_file;
static unsigned music_gen_playing;
static int32_t music_gain, music_gain_step;
#define GAIN_FULL (1 << 16)

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// A RIFF WAVE file of PCM, mono, 16 bits, at PORT_AUDIO_RATE
static bool load_wav(const char *path, sound_t *s)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    uint8_t header[12], chunk[8], fmt[16];
    bool fmt_ok = false, ok = false;
    if (fread(header, 1, 12, f) == 12 && !memcmp(header, "RIFF", 4) && !memcmp(header + 8, "WAVE", 4))
        while (fread(chunk, 1, 8, f) == 8)
        {
            uint32_t size = le32(chunk + 4);
            if (!memcmp(chunk, "fmt ", 4) && size >= 16 && fread(fmt, 1, 16, f) == 16)
            {
                fmt_ok = (fmt[0] | fmt[1] << 8) == 1 && (fmt[2] | fmt[3] << 8) == 1 && le32(fmt + 4) == PORT_AUDIO_RATE &&
                         (fmt[14] | fmt[15] << 8) == 16;
                size -= 16;
            }
            else if (!memcmp(chunk, "data", 4) && fmt_ok && size >= 2 && size < (1 << 24))
            {
                s->length = size / 2;
                if (!(s->samples = malloc(s->length * sizeof(int16_t))))
                    break;
                uint8_t *bytes = (uint8_t *)s->samples;
                if (fread(bytes, 2, s->length, f) != (size_t)s->length)
                    break;
                for (int i = 0; i < s->length; i++) // little-endian in the file
                    s->samples[i] = (int16_t)(bytes[2 * i] | bytes[2 * i + 1] << 8);
                ok = true;
                break;
            }
            if (fseek(f, size + (size & 1), SEEK_CUR) != 0) // chunks are padded to even sizes
                break;
        }
    fclose(f);
    if (!ok)
    {
        free(s->samples);
        s->samples = NULL;
        s->length = 0;
    }
    return ok;
}

void audio_load(const char *data_dir)
{
    static const int sound_ids[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 13, 14, 15, 16, 23, 35, 37, 38, 40, 50, 51, 54, 55};
    char path[512];
    for (size_t i = 0; i < sizeof(sound_ids) / sizeof(*sound_ids); i++)
    {
        snprintf(path, sizeof(path), "%s/snd%d.wav", data_dir, sound_ids[i]);
        if (!load_wav(path, &sounds[sound_ids[i]]))
            printf("Celeste: no sound %s (missing or not 22050 Hz mono 16-bit): left out\n", path);
    }
    snprintf(music_dir, sizeof(music_dir), "%s", data_dir);
    for (int i = 0; i <= 40; i += 10) // played from the card when asked for: only told here
    {
        snprintf(path, sizeof(path), "%s/mus%d.pcm", data_dir, i);
        FILE *f = fopen(path, "rb");
        if (f)
            fclose(f);
        else
            printf("Celeste: no music %s: left out\n", path);
    }
    port_audio_lock();
    port_audio_start(PORT_AUDIO_RATE);
    port_audio_unlock();
}

void audio_sfx(int id)
{
    if (id < 0 || id >= SOUNDS || !sounds[id].samples)
        return;
    port_audio_lock();
    for (int i = 0; i < CHANNELS; i++)
        if (!channels[i].sound)
        {
            channels[i].sound = &sounds[id];
            channels[i].pos = 0;
            break;
        }
    port_audio_unlock();
}

void audio_music(int index, int fade_ms)
{
    port_audio_lock();
    music_want = index < 0 ? -1 : index / 10 * 10;
    music_fade_ms = fade_ms > 0 ? fade_ms : 0;
    music_gen++;
    port_audio_unlock();
}

int audio_music_now(void)
{
    port_audio_lock();
    int index = music_want;
    port_audio_unlock();
    return index;
}

void audio_pause(bool on)
{
    port_audio_lock();
    paused = on;
    port_audio_unlock();
}

// The sound thread's side of a new request: the file opened (outside the lock), the fade set
static void music_start(int want, int fade_ms)
{
    int32_t step = fade_ms ? GAIN_FULL / (fade_ms * (PORT_AUDIO_RATE / 1000)) + 1 : GAIN_FULL;
    if (want < 0) // a fade out of what plays, or a stop
    {
        music_gain_step = -step;
        return;
    }
    if (music_file)
        fclose(music_file);
    char path[440];
    snprintf(path, sizeof(path), "%s/mus%d.pcm", music_dir, want);
    music_file = fopen(path, "rb");
    music_gain = fade_ms ? 0 : GAIN_FULL;
    music_gain_step = step;
}

// frames samples of the music into out (zeros where there's none), the file looped
static void music_read(int16_t *out, int frames)
{
    static uint8_t bytes[2 * 512];
    int done = 0;
    bool rewound = false; // and nothing read since: an empty file
    while (music_file && done < frames)
    {
        int n = frames - done > 512 ? 512 : frames - done;
        size_t got = fread(bytes, 2, n, music_file);
        for (size_t i = 0; i < got; i++)
            out[done + i] = (int16_t)(bytes[2 * i] | bytes[2 * i + 1] << 8);
        done += got;
        rewound = rewound && got == 0;
        if (got < (size_t)n)
        {
            if (ferror(music_file) || rewound || fseek(music_file, 0, SEEK_SET) != 0)
            {
                fclose(music_file); // a read error, or an empty file: no music until the next request
                music_file = NULL;
            }
            rewound = true;
        }
    }
    memset(out + done, 0, (frames - done) * sizeof(*out));
}

void port_audio_mix(int16_t *stereo, int frames)
{
    // Mono into the second half of the stereo buffer, spread from the front at the end: no other buffer
    int16_t *mono = stereo + frames;
    port_audio_lock();
    bool hold = paused;
    unsigned gen = music_gen;
    int want = music_want, fade_ms = music_fade_ms;
    port_audio_unlock();

    if (gen != music_gen_playing)
    {
        music_gen_playing = gen;
        music_start(want, fade_ms);
    }
    if (hold || !music_file)
        memset(mono, 0, frames * sizeof(*mono));
    else
    {
        music_read(mono, frames);
        for (int i = 0; i < frames; i++)
        {
            music_gain += music_gain_step;
            if (music_gain >= GAIN_FULL)
                music_gain = GAIN_FULL, music_gain_step = 0;
            else if (music_gain <= 0)
            {
                music_gain = 0;
                if (music_file) // faded out: stopped
                    fclose(music_file);
                music_file = NULL;
                memset(mono + i, 0, (frames - i) * sizeof(*mono));
                break;
            }
            mono[i] = (int16_t)(mono[i] * music_gain >> 16);
        }
    }

    port_audio_lock();
    if (!paused)
        for (int c = 0; c < CHANNELS; c++)
        {
            if (!channels[c].sound)
                continue;
            const sound_t *s = channels[c].sound;
            int n = s->length - channels[c].pos < frames ? s->length - channels[c].pos : frames;
            for (int i = 0; i < n; i++)
            {
                int v = mono[i] + s->samples[channels[c].pos + i];
                mono[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
            }
            channels[c].pos += n;
            if (channels[c].pos >= s->length)
                channels[c].sound = NULL;
        }
    port_audio_unlock();
    for (int i = 0; i < frames; i++)
        stereo[2 * i] = stereo[2 * i + 1] = mono[i];
}
