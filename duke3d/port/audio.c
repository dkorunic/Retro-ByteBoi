// The audio library's output driver (dsl.h) on port.h, in place of chocolate_duke3D's SDL_mixer dsl.c: the
// platform pulls mixed sound with port_audio_mix(), which runs the library's mixer for each new buffer, and adds
// the music (music.c).
#include <stdlib.h>
#include <string.h>
#include "audiolib/dsl.h"
#include "audiolib/interrup.h"
#include "port.h"

extern volatile int MV_MixPage;

static void (*mix_callback)(void);
static volatile char *buffer_start;
static int division_bytes, remaining, mix_mode, sample_rate;
static volatile int playing;

char *DSL_ErrorString(int ErrorNumber)
{
    return ErrorNumber == DSL_Ok ? "Driver ok." : "Driver error.";
}

int DSL_Init(void)
{
    return DSL_Ok;
}

void DSL_Shutdown(void)
{
    DSL_StopPlayback();
}

int DSL_BeginBufferedPlayback(char *BufferStart, int BufferSize, int NumDivisions, unsigned SampleRate, int MixMode,
                              void (*CallBackFunc)(void))
{
    if (playing)
        return DSL_Error;
    port_audio_lock();
    mix_callback = CallBackFunc;
    buffer_start = BufferStart;
    division_bytes = BufferSize / NumDivisions;
    remaining = 0;
    mix_mode = MixMode;
    sample_rate = SampleRate;
    playing = 1;
    port_audio_unlock();
    port_audio_start(SampleRate);
    return DSL_Ok;
}

void DSL_StopPlayback(void)
{
    if (!playing)
        return;
    port_audio_stop();
    port_audio_lock();
    playing = 0;
    port_audio_unlock();
}

unsigned DSL_GetPlaybackRate(void)
{
    return sample_rate;
}

// The library guards its voice lists with these, from the game's side; the mixer runs with the lock held
unsigned long DisableInterrupts(void)
{
    port_audio_lock();
    return 0;
}

void RestoreInterrupts(unsigned long flags)
{
    port_audio_unlock();
}

void port_audio_mix(int16_t *out, int frames)
{
    int channels = (mix_mode & STEREO) ? 2 : 1, sixteen = (mix_mode & SIXTEEN_BIT) != 0;
    int frame_bytes = channels << sixteen;
    int16_t *start = out;
    int total = frames;

    port_audio_lock();
    while (playing && frames > 0)
    {
        if (remaining < frame_bytes)
        {
            mix_callback(); // mixes the next division into MV_MixPage
            remaining = division_bytes;
        }
        const volatile char *src = buffer_start + MV_MixPage * division_bytes + (division_bytes - remaining);
        int n = remaining / frame_bytes < frames ? remaining / frame_bytes : frames;
        for (int i = 0; i < n; i++, src += frame_bytes, out += 2)
        {
            int16_t left, right;
            if (sixteen)
            {
                left = (int16_t)((uint8_t)src[0] | (uint8_t)src[1] << 8);
                right = channels == 2 ? (int16_t)((uint8_t)src[2] | (uint8_t)src[3] << 8) : left;
            }
            else
            {
                left = ((uint8_t)src[0] - 128) << 8;
                right = channels == 2 ? ((uint8_t)src[1] - 128) << 8 : left;
            }
            out[0] = left;
            out[1] = right;
        }
        remaining -= n * frame_bytes;
        frames -= n;
    }
    if (frames > 0)
        memset(out, 0, frames * 2 * sizeof(*out));
    port_audio_unlock();
    port_music_mix(start, total); // under the music's own lock
}
