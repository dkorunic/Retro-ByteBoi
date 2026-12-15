// The music driver (audiolib/music.h), in place of chocolate_duke3D's SDL_mixer sdl_midi.c: Duke's MIDI songs on
// prboom-go's OPL player (Chocolate Doom's: its MIDI sequencer on DOSBox's OPL2 emulator, port.cmake builds it from
// prboom-go's sources), with Duke's own instruments: the GRP's timbre bank (d3dtimbr.tmb, which the game registers
// at startup, loadtmb()), in Apogee's format, converted to the player's GENMIDI. The player's output is added to
// the sound effects in port_audio_mix() (audio.c), at their rate.
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "audiolib/dsl.h"
#include "audiolib/music.h"
#include "filesystem.h"
#include "oplplayer.h"
#include "port.h"

// GENMIDI (Doom's instrument lump), as oplplayer.c reads it: 128 melodic instruments, then 47 percussion ones for
// notes 35-81
#define GENMIDI_FLAG_FIXED 0x0001
#define PERCUSSION_FIRST 35
#define PERCUSSION_LAST 81
typedef struct __attribute__((packed))
{
    uint8_t tremolo, attack, sustain, waveform, scale, level;
} genmidi_op_t;
typedef struct __attribute__((packed))
{
    genmidi_op_t modulator;
    uint8_t feedback;
    genmidi_op_t carrier;
    uint8_t unused;
    int16_t base_note_offset;
} genmidi_voice_t;
typedef struct __attribute__((packed))
{
    uint16_t flags;
    uint8_t fine_tuning, fixed_note;
    genmidi_voice_t voices[2];
} genmidi_instr_t;
_Static_assert(sizeof(genmidi_instr_t) == 36, "GENMIDI's instrument layout");

static struct __attribute__((packed))
{
    char header[8];
    genmidi_instr_t instrs[128 + PERCUSSION_LAST - PERCUSSION_FIRST + 1];
} genmidi;
static int8_t timbre_velocity[256]; // Apogee's per-timbre velocity offset, which GENMIDI has no field for
static int have_bank, initialized, playing, volume = 255;
static int loading, out_of_memory; // a song being read: the reader backs out of a failed allocation (checked())
static const void *song;
static long nonzero_samples;

// An Apogee timbre's operator (0 modulator, 1 carrier): its fields are the OPL registers', as GENMIDI's
static void timbre_operator(genmidi_op_t *op, const uint8_t *timbre, int i)
{
    op->tremolo = timbre[0 + i];        // 0x20: SAVEK
    op->scale = timbre[2 + i] & 0xc0;   // 0x40: Level, key scaling
    op->level = timbre[2 + i] & 0x3f;   //       and attenuation
    op->attack = timbre[4 + i];         // 0x60: Env1
    op->sustain = timbre[6 + i];        // 0x80: Env2
    op->waveform = timbre[8 + i];       // 0xE0: Wave
}

// Apogee's TIMBRE[256] (al_midi.c AL_RegisterTimbreBank: 13 bytes each; 0-127 the General MIDI programs, 128 +
// note the percussion) as GENMIDI. Pitch: Apogee plays note + Transpose (al_midi.c AL_SetVoicePitch: note +
// Transpose - 12 on a table an octave below the player's), the player note + base_note_offset an octave up: the
// offset is Transpose - 12. A percussion timbre's Transpose is its fixed note, on Apogee's scale: fixed_note
// Transpose - 12 likewise.
void MUSIC_RegisterTimbreBank(unsigned char *timbres)
{
    port_music_lock(); // the player reads the bank in place while it plays
    memcpy(genmidi.header, "#OPL_II#", sizeof(genmidi.header));
    for (int i = 0; i < 256; i++)
    {
        const uint8_t *timbre = timbres + 13 * i;
        int note = i - 128, transpose = (int8_t)timbre[11];
        genmidi_instr_t *instr;
        timbre_velocity[i] = (int8_t)timbre[12];
        if (i < 128)
            instr = &genmidi.instrs[i];
        else if (note >= PERCUSSION_FIRST && note <= PERCUSSION_LAST)
            instr = &genmidi.instrs[128 + note - PERCUSSION_FIRST];
        else
            continue;
        memset(instr, 0, sizeof(*instr));
        timbre_operator(&instr->voices[0].modulator, timbre, 0);
        timbre_operator(&instr->voices[0].carrier, timbre, 1);
        instr->voices[0].feedback = timbre[10];
        if (i < 128)
            instr->voices[0].base_note_offset = transpose - 12;
        else
        {
            instr->flags = GENMIDI_FLAG_FIXED;
            instr->fixed_note = transpose >= 12 ? transpose - 12 : 0;
        }
    }
    have_bank = 1;
    port_music_unlock();
}

static uint32_t read_be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

static uint32_t read_varlen(const uint8_t **p, const uint8_t *end)
{
    uint32_t value = 0;
    while (*p < end)
    {
        uint8_t byte = *(*p)++;
        value = value << 7 | (byte & 0x7f);
        if (!(byte & 0x80))
            break;
    }
    return value;
}

// Apogee adds the timbre's velocity offset to each note's (al_midi.c AL_SetVoiceVolume), 132 of Duke's 256 timbres
// have one (-50 to +50): added to the song's note-on velocities instead, as the player has no such field. Clamped
// to 1-127: 0 would make it a note-off. The programs are tracked per track, in file order (each of Duke's songs
// sets them in the track that plays them). Returns the longest track's ticks: a song with none, or with a time
// division of 0 (the player divides by it), would hang or crash the player on the audio task: 0 rejects it.
static uint32_t apply_timbre_velocities(uint8_t *mid, uint32_t len)
{
    uint8_t program[16] = {0};
    const uint8_t *end = mid + len;
    uint32_t longest = 0;
    if (len < 14 || memcmp(mid, "MThd", 4) || !(mid[12] << 8 | mid[13]))
        return 0;
    // Lengths are checked against what's left before they move a pointer: no pointer past the data's end
    uint32_t header = read_be32(mid + 4);
    if (header > len - 8)
        return 0;
    uint8_t *track = mid + 8 + header;
    while (end - track >= 8 && !memcmp(track, "MTrk", 4))
    {
        const uint8_t *p = track + 8, *track_end = end;
        uint32_t track_len = read_be32(track + 4);
        if (track_len <= (size_t)(end - p))
            track_end = p + track_len;
        uint8_t running = 0;
        uint32_t ticks = 0;
        while (p < track_end)
        {
            ticks += read_varlen(&p, track_end); // delta time
            longest = ticks > longest ? ticks : longest;
            if (p >= track_end)
                break;
            uint8_t status = (*p & 0x80) ? *p++ : running;
            if (status == 0xff || status == 0xf0 || status == 0xf7) // meta: type, length, data; sysex: length, data
            {
                if (status == 0xff && ++p >= track_end)
                    break;
                uint32_t skip = read_varlen(&p, track_end);
                if (skip > (size_t)(track_end - p))
                    break;
                p += skip;
                continue;
            }
            if (!(status & 0x80) || p >= track_end)
                break; // no status to run on: not MIDI as we know it
            running = status;
            int type = status & 0xf0, channel = status & 0x0f;
            if (type == 0xc0)
                program[channel] = *p & 0x7f;
            else if (type == 0x90 && p + 1 < track_end && p[1])
            {
                int timbre = channel == 9 ? 128 + (p[0] & 0x7f) : program[channel];
                int velocity = p[1] + timbre_velocity[timbre];
                ((uint8_t *)p)[1] = velocity < 1 ? 1 : velocity > 127 ? 127 : velocity;
            }
            p += (type == 0xc0 || type == 0xd0) ? 1 : 2;
        }
        track = (uint8_t *)track_end;
    }
    return longest;
}

// Duke's volume (0-255) on the player's (0-15)
static void apply_volume(void)
{
    if (initialized)
        opl_synth_player.setvolume((volume * 15 + 127) / 255);
}

char *MUSIC_ErrorString(int ErrorNumber)
{
    return ErrorNumber == MUSIC_Ok ? "Music ok." : "Music error.";
}

int MUSIC_Init(int SoundCard, int Address)
{
    return MUSIC_Ok; // the player starts with the first song, at the sound effects' rate
}

int MUSIC_StopSong(void)
{
    port_music_lock();
    if (song)
    {
        opl_synth_player.stop();
        opl_synth_player.unregistersong(song);
        song = NULL;
    }
    playing = 0;
    port_music_unlock();
    return MUSIC_Ok;
}

int MUSIC_Shutdown(void)
{
    MUSIC_StopSong();
    port_music_lock();
    if (initialized)
        opl_synth_player.shutdown();
    initialized = 0;
    port_music_unlock();
    return MUSIC_Ok;
}

// The song, a MIDI file, by name from the GRP (or the data directory), as upstream's sdl_midi.c
int MUSIC_PlaySong(char *songFilename, int loopflag)
{
    MUSIC_StopSong();
    unsigned rate = DSL_GetPlaybackRate();
    if (!have_bank || !rate)
    {
        printf("Music: no %s, no music.\n", have_bank ? "sound output" : "timbre bank (d3dtimbr.tmb)");
        return MUSIC_Error;
    }
    int32_t fd = kopen4load(songFilename, 0);
    if (fd == -1)
    {
        printf("Music: %s not found.\n", songFilename);
        return MUSIC_Error;
    }
    int32_t len = kfilelength(fd);
    uint8_t *data = len > 0 ? malloc(len) : NULL;
    int ok = data && kread(fd, data, len) == len;
    kclose(fd);
    if (!ok)
    {
        printf("Music: %s %s.\n", songFilename, data || len <= 0 ? "not read" : "doesn't fit in memory");
        free(data);
        return MUSIC_Error;
    }
    if (!apply_timbre_velocities(data, len))
    {
        printf("Music: %s isn't a MIDI song that plays (no time division or no events after a time).\n", songFilename);
        free(data);
        return MUSIC_Error;
    }

    port_music_lock();
    if (!initialized)
        initialized = opl_synth_player.init(rate);
    port_music_unlock();
    // Parsed outside the lock (the mixer would wait through it: the DAC repeats stale buffers), no song playing.
    // A song takes ~6 times its file (20 bytes an event): STREETS.MID ~300 KB of PSRAM. Too big, it's left out.
    loading = 1, out_of_memory = 0;
    const void *parsed = initialized ? opl_synth_player.registersong(data, len) : NULL;
    loading = 0;
    port_music_lock();
    if ((song = parsed))
    {
        apply_volume();
        opl_synth_player.play(song, loopflag);
        playing = 1;
    }
    port_music_unlock();
    free(data); // the reader keeps copies of what it needs
    if (!song)
    {
        printf("Music: %s %s.\n", songFilename, out_of_memory ? "doesn't fit in memory" : "doesn't play");
        return MUSIC_Error;
    }
    printf("Music: %s\n", songFilename);
    return MUSIC_Ok;
}

void PlayMusic(char *fileName)
{
    MUSIC_PlaySong(fileName, MUSIC_LoopSong);
}

void MUSIC_SetVolume(int vol)
{
    port_music_lock();
    volume = vol < 0 ? 0 : vol > 255 ? 255 : vol;
    apply_volume();
    port_music_unlock();
}

int MUSIC_GetVolume(void)
{
    return volume;
}

int MUSIC_SongPlaying(void)
{
    return playing;
}

void MUSIC_Continue(void)
{
    port_music_lock();
    if (song)
        opl_synth_player.resume();
    playing = song != NULL;
    port_music_unlock();
}

void MUSIC_Pause(void)
{
    port_music_lock();
    if (song)
        opl_synth_player.pause();
    playing = 0;
    port_music_unlock();
}

// Adds the music to the platform's buffer (port_audio_mix). Not while paused or silent: the synth rendered silence
// for nothing (the song waits meanwhile, as Doom's at volume 0)
void port_music_mix(int16_t *out, int frames)
{
    static int16_t buffer[2 * 256];
    port_music_lock();
    if (!song || !playing || !volume)
        frames = 0;
    while (frames > 0)
    {
        int n = frames < 256 ? frames : 256;
        opl_synth_player.render(buffer, n);
        for (int i = 0; i < 2 * n; i++)
        {
            int sample = out[i] + buffer[i];
            nonzero_samples += buffer[i] != 0;
            out[i] = sample > 32767 ? 32767 : sample < -32768 ? -32768 : sample;
        }
        out += 2 * n;
        frames -= n;
    }
    port_music_unlock();
}

long port_music_nonzero(void)
{
    return nonzero_samples;
}

// What the game doesn't use, or this player doesn't do (no song positions, fades or per-channel routing)
void MUSIC_SetMaxFMMidiChannel(int channel) {}
void MUSIC_SetMidiChannelVolume(int channel, int volume) {}
void MUSIC_ResetMidiChannelVolumes(void) {}
void MUSIC_SetLoopFlag(int loopflag) {}
void MUSIC_SetContext(int context) {}
int MUSIC_GetContext(void) { return 0; }
void MUSIC_SetSongTick(uint32_t PositionInTicks) {}
void MUSIC_SetSongTime(uint32_t milliseconds) {}
void MUSIC_SetSongPosition(int measure, int beat, int tick) {}
void MUSIC_GetSongPosition(songposition *pos) {}
void MUSIC_GetSongLength(songposition *pos) {}
int MUSIC_FadeVolume(int tovolume, int milliseconds) { MUSIC_SetVolume(tovolume); return MUSIC_Ok; }
int MUSIC_FadeActive(void) { return 0; }
void MUSIC_StopFade(void) {}
void MUSIC_RerouteMidiChannel(int channel, int cdecl (*function)(int event, int c1, int c2)) {}

// What the player needs of the rest of PrBoom (oplplayer.c, midifile.c, opl_queue.c): its log, its zone allocator
// (PrBoom's malloc() is Z_Malloc(); never NULL there, as here but while a song is read: MIDI_LoadFile checks and
// backs out, the rest of the player doesn't check), and the GENMIDI lump
static void *checked(void *p)
{
    out_of_memory |= !p;
    if (!p && !loading)
    {
        printf("Music: out of memory.\n");
        exit(1);
    }
    return p;
}

void lprintf(int level, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vprintf(fmt, args);
    va_end(args);
}

void *Z_Malloc(size_t size, int tag, void **user)
{
    return checked(malloc(size ? size : 1));
}

void *Z_Calloc(size_t n, size_t size, int tag, void **user)
{
    return checked(calloc(n ? n : 1, size ? size : 1));
}

void *Z_Realloc(void *p, size_t size, int tag, void **user)
{
    return checked(realloc(p, size ? size : 1));
}

void Z_Free(void *p)
{
    free(p);
}

int W_GetNumForName(const char *name)
{
    return 0; // only ever "GENMIDI"
}

const void *W_CacheLumpNum(int lump)
{
    return &genmidi;
}

void W_UnlockLumpNum(int lump) {}
