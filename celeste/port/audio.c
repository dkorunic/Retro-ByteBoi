// Celeste's sound, as sdl12main.c's SDL_mixer use: the sound effects (snd*.wav, 22050 Hz mono 16-bit) read into memory
// at start and mixed on 8 channels (SDL_mixer's default: a sound with every channel busy isn't played), the music
// (mus*.pcm: make_data.sh's conversion of upstream's Ogg files, raw 16-bit at 22050 Hz) streamed from the card,
// looped, music(index, fade)'s fades in and out, everything held while paused. The game thread only changes the
// requests, under port_audio_lock. The music file is opened and read by port_audio_read, on the platform's reader
// thread, into a ring of RING samples; port_audio_mix (the sound thread) only takes from the ring. A slow card
// empties the ring and the music drops out while the sound effects play on: neither the game nor the sound thread
// ever waits for the card (an output run dry repeats its last buffers on the device: a buzz).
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
// The music read ahead (under the lock): samples [ring_tail, ring_head) of the file asked for by request ring_gen;
// music_stop: the mixer faded out request music_stop (the reader closes its file)
#define RING 8192 // 372 ms
static int16_t ring[RING];
static unsigned ring_head, ring_tail, ring_gen, music_stop;
// The reader thread's own: its file and the request it is of
static FILE *music_file;
static unsigned reader_gen;
static bool rewound; // and nothing read since
// The sound thread's own: the request heard last, the one whose music plays (src), its volume (1 << 16 is full)
// and its step a sample
static unsigned mix_gen, mix_src;
static bool mix_on;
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

// The reader thread (the platform's): opens the music asked for and keeps the ring full, looping the file. True if it
// read something (call it again), false when there was nothing to do (the ring full, no music).
bool port_audio_read(void)
{
    port_audio_lock();
    unsigned gen = music_gen, stop = music_stop, room = RING - (ring_head - ring_tail);
    int want = music_want;
    port_audio_unlock();
    if (gen != reader_gen && want >= 0) // a new track; a fade out (want < 0) goes on reading the old one
    {
        if (music_file)
            fclose(music_file);
        char path[440];
        snprintf(path, sizeof(path), "%s/mus%d.pcm", music_dir, want);
        rewound = false;
        music_file = fopen(path, "rb");
        printf("Celeste: music %s %s\n", path, music_file ? "playing" : "missing");
        port_audio_lock();
        ring_head = ring_tail = 0;
        ring_gen = gen;
        port_audio_unlock();
        room = RING;
    }
    reader_gen = gen;
    if (music_file && stop == ring_gen) // faded out
    {
        fclose(music_file);
        music_file = NULL;
    }
    if (!music_file || room < 512)
        return false;

    static uint8_t bytes[2 * 512];
    static int16_t samples[512];
    size_t got = fread(bytes, 2, 512, music_file);
    for (size_t i = 0; i < got; i++)
        samples[i] = (int16_t)(bytes[2 * i] | bytes[2 * i + 1] << 8);
    rewound = rewound && got == 0;
    if (got < 512)
    {
        if (ferror(music_file) || rewound || fseek(music_file, 0, SEEK_SET) != 0) // an error, or an empty file
        {
            printf("Celeste: music unreadable, stopped\n");
            fclose(music_file);
            music_file = NULL;
        }
        rewound = true;
    }
    // Into the ring even if a new track was asked for meanwhile: the mixer takes only ring_gen's, the next call empties
    // it for the new one. A fade out (want < 0) keeps feeding it until the mixer reaches silence (music_stop).
    port_audio_lock();
    for (size_t i = 0; i < got; i++)
        ring[ring_head++ % RING] = samples[i];
    port_audio_unlock();
    return true;
}

void port_audio_mix(int16_t *stereo, int frames)
{
    // Mono into the second half of the stereo buffer, spread from the front at the end: no other buffer
    int16_t *mono = stereo + frames;
    port_audio_lock();
    bool hold = paused;
    unsigned gen = music_gen;
    int want = music_want, fade_ms = music_fade_ms;
    if (gen != mix_gen) // a new request: its fade
    {
        mix_gen = gen;
        int32_t step = fade_ms ? GAIN_FULL / (fade_ms * (PORT_AUDIO_RATE / 1000)) + 1 : GAIN_FULL;
        if (want < 0) // a fade out of what plays, or a stop
            music_gain_step = -step;
        else
        {
            mix_src = gen, mix_on = true;
            music_gain = fade_ms ? 0 : GAIN_FULL;
            music_gain_step = step;
        }
    }
    int got = 0; // the music there is (a slow card: less than frames, the rest silence)
    if (!hold && mix_on && ring_gen == mix_src)
        for (; got < frames && ring_tail != ring_head; got++)
            mono[got] = ring[ring_tail++ % RING];
    port_audio_unlock();

    memset(mono + got, 0, (frames - got) * sizeof(*mono));
    if (got)
    {
        for (int i = 0; i < got; i++)
        {
            music_gain += music_gain_step;
            if (music_gain >= GAIN_FULL)
                music_gain = GAIN_FULL, music_gain_step = 0;
            else if (music_gain <= 0) // faded out: stopped, the reader closes its file
            {
                music_gain = 0;
                mix_on = false;
                port_audio_lock();
                music_stop = mix_src;
                port_audio_unlock();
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
