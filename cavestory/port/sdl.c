// port/SDL/SDL.h's calls on port.h. Video: the video surface (320x240, 16 bits) is the platform's frame: NXEngine
// draws into it and SDL_Flip presents it. Its pixels are RGB565 stored big-endian (SDL_MapRGB gives them so), as the
// display takes them. Sheets loaded from the game's 1, 4 and 8-bit BMPs are 8-bit surfaces, blitted to 16 bits
// through their palette (a table per surface). Audio: the callback (NXEngine's sslib mixer) runs in port_audio_mix,
// under port_audio_lock, which SDL_LockAudio takes too. Time: port.h's clock less the time spent in retro-go's menus.
#include <stdio.h>
#include "SDL/SDL.h"
#include "port.h"

int SDL_Init(Uint32 flags) { return 0; }
void SDL_Quit(void) {}
char *SDL_GetError(void) { return (char *)"not on the ByteBoi"; }
char *SDL_getenv(const char *name) { return NULL; }

// Time
static int64_t skipped_us, last_us;
static int skip_due;
Uint32 SDL_GetTicks(void)
{
    int64_t now = port_time_us();
    if (skip_due) // resume where the game last looked: it doesn't run the missed ticks
        skipped_us = now - last_us, skip_due = 0;
    last_us = now - skipped_us;
    return (Uint32)(last_us / 1000);
}
void SDL_Delay(Uint32 ms) { port_sleep_us(ms > 1000000 ? 1000000000 : (int)ms * 1000); }
void port_skip_time(void) // after retro-go's menus, which took the keys
{
    skip_due = 1;
    port_input_menu_closed();
}

// Pixels: RGB565 with its bytes swapped (the display's big-endian on a little-endian CPU)
static inline Uint16 swap16(Uint16 v) { return (Uint16)(v << 8 | v >> 8); }
static inline Uint16 rgb565(Uint8 r, Uint8 g, Uint8 b)
{
    return swap16((Uint16)((r & 0xf8) << 8 | (g & 0xfc) << 3 | b >> 3));
}

static SDL_PixelFormat *new_format(int bpp)
{
    SDL_PixelFormat *f = calloc(1, sizeof(*f));
    if (!f)
        return NULL;
    f->BitsPerPixel = (Uint8)bpp, f->BytesPerPixel = (Uint8)(bpp / 8), f->alpha = 255;
    if (bpp == 8)
    {
        f->palette = calloc(1, sizeof(SDL_Palette));
        if (f->palette && !(f->palette->colors = calloc(256, sizeof(SDL_Color))))
            free(f->palette), f->palette = NULL;
        if (!f->palette)
        {
            free(f);
            return NULL;
        }
        f->palette->ncolors = 256;
    }
    else
        f->Rmask = 0xf800, f->Gmask = 0x07e0, f->Bmask = 0x001f;
    return f;
}
static void free_format(SDL_PixelFormat *f)
{
    if (f && f->palette)
        free(f->palette->colors), free(f->palette);
    free(f);
}

// width x height, 8 or 16 bits, packed rows; pixels NULL: allocated, zero
static SDL_Surface *new_surface(int width, int height, int bpp, void *pixels)
{
    if (width <= 0 || height <= 0 || (bpp != 8 && bpp != 16))
        return NULL;
    SDL_Surface *s = calloc(1, sizeof(*s));
    if (!s || !(s->format = new_format(bpp)))
    {
        free(s);
        return NULL;
    }
    s->w = width, s->h = height, s->pitch = (Uint16)(width * bpp / 8);
    s->pixels = pixels ? pixels : calloc(height, s->pitch);
    s->owns_pixels = !pixels;
    if (!s->pixels)
    {
        free_format(s->format), free(s);
        return NULL;
    }
    s->clip_rect = (SDL_Rect){0, 0, (Uint16)width, (Uint16)height};
    return s;
}

SDL_Surface *SDL_CreateRGBSurface(Uint32 flags, int width, int height, int depth, Uint32 Rmask, Uint32 Gmask,
                                  Uint32 Bmask, Uint32 Amask)
{
    return new_surface(width, height, depth, NULL);
}

void SDL_FreeSurface(SDL_Surface *s)
{
    if (!s || !s->owns_pixels) // the video surface stays (SDL 1.2's too)
        return;
    free(s->pixels);
    free_format(s->format);
    free(s);
}

static SDL_Surface *video;
static SDL_VideoInfo video_info;
SDL_Surface *SDL_SetVideoMode(int width, int height, int bpp, Uint32 flags)
{
    if (width != PORT_WIDTH || height != PORT_HEIGHT || bpp != 16) // the options' other resolutions: refused
        return NULL;
    if (!video && !(video = new_surface(PORT_WIDTH, PORT_HEIGHT, 16, port_framebuffer())))
        return NULL;
    video->flags = flags & (SDL_HWPALETTE | SDL_FULLSCREEN);
    video->clip_rect = (SDL_Rect){0, 0, PORT_WIDTH, PORT_HEIGHT};
    return video;
}
const SDL_VideoInfo *SDL_GetVideoInfo(void)
{
    static SDL_PixelFormat *fmt;
    if (!fmt)
        fmt = new_format(16);
    video_info.vfmt = fmt;
    return &video_info;
}
int SDL_Flip(SDL_Surface *screen)
{
    port_present();
    return 0;
}
void SDL_WM_SetCaption(const char *title, const char *icon) {}
int SDL_ShowCursor(int toggle) { return 0; }
void SDL_WarpMouse(Uint16 x, Uint16 y) {}
Uint8 SDL_GetAppState(void) { return SDL_APPACTIVE | SDL_APPINPUTFOCUS | SDL_APPMOUSEFOCUS; }

int SDL_SetColors(SDL_Surface *s, SDL_Color *colors, int first, int n)
{
    SDL_Palette *p = s ? s->format->palette : NULL;
    if (!p || first < 0 || n < 0 || first + n > 256)
        return 0;
    memcpy(p->colors + first, colors, n * sizeof(*colors));
    s->format->lut_valid = 0;
    return 1;
}
int SDL_SetColorKey(SDL_Surface *s, Uint32 flag, Uint32 key)
{
    if (flag & SDL_SRCCOLORKEY)
        s->flags |= SDL_SRCCOLORKEY, s->format->colorkey = key;
    else
        s->flags &= ~SDL_SRCCOLORKEY;
    return 0;
}
int SDL_SetAlpha(SDL_Surface *s, Uint32 flag, Uint8 alpha)
{
    if (flag & SDL_SRCALPHA)
        s->flags |= SDL_SRCALPHA, s->format->alpha = alpha;
    else
        s->flags &= ~SDL_SRCALPHA;
    return 0;
}

// 8 bits: the nearest of the palette's colours (SDL 1.2's SDL_FindColor: the first of the least distance)
Uint32 SDL_MapRGB(const SDL_PixelFormat *f, Uint8 r, Uint8 g, Uint8 b)
{
    if (f->BitsPerPixel == 16)
        return rgb565(r, g, b);
    Uint32 best = 0, best_d = ~0u;
    for (int i = 0; i < f->palette->ncolors; i++)
    {
        const SDL_Color *c = &f->palette->colors[i];
        int dr = c->r - r, dg = c->g - g, db = c->b - b;
        Uint32 d = (Uint32)(dr * dr + dg * dg + db * db);
        if (d < best_d)
        {
            best = (Uint32)i, best_d = d;
            if (!d)
                break;
        }
    }
    return best;
}
void SDL_GetRGB(Uint32 pixel, const SDL_PixelFormat *f, Uint8 *r, Uint8 *g, Uint8 *b)
{
    if (f->BitsPerPixel == 8)
    {
        const SDL_Color *c = &f->palette->colors[pixel & 0xff];
        *r = c->r, *g = c->g, *b = c->b;
        return;
    }
    Uint16 v = swap16((Uint16)pixel);
    *r = (Uint8)((v >> 8 & 0xf8) | v >> 13), *g = (Uint8)((v >> 3 & 0xfc) | (v >> 9 & 3)),
    *b = (Uint8)((v << 3 & 0xf8) | (v >> 2 & 7));
}

int SDL_SetClipRect(SDL_Surface *s, const SDL_Rect *rect)
{
    if (!s)
        return 0;
    if (!rect)
    {
        s->clip_rect = (SDL_Rect){0, 0, (Uint16)s->w, (Uint16)s->h};
        return 1;
    }
    int x0 = rect->x < 0 ? 0 : rect->x, y0 = rect->y < 0 ? 0 : rect->y;
    int x1 = rect->x + rect->w > s->w ? s->w : rect->x + rect->w;
    int y1 = rect->y + rect->h > s->h ? s->h : rect->y + rect->h;
    if (x1 < x0)
        x1 = x0;
    if (y1 < y0)
        y1 = y0;
    s->clip_rect = (SDL_Rect){(Sint16)x0, (Sint16)y0, (Uint16)(x1 - x0), (Uint16)(y1 - y0)};
    return x1 > x0 && y1 > y0;
}

int SDL_FillRect(SDL_Surface *dst, SDL_Rect *dstrect, Uint32 color)
{
    const SDL_Rect *c = &dst->clip_rect;
    int x0 = c->x, y0 = c->y, x1 = c->x + c->w, y1 = c->y + c->h;
    if (dstrect)
    {
        if (dstrect->x > x0)
            x0 = dstrect->x;
        if (dstrect->y > y0)
            y0 = dstrect->y;
        if (dstrect->x + dstrect->w < x1)
            x1 = dstrect->x + dstrect->w;
        if (dstrect->y + dstrect->h < y1)
            y1 = dstrect->y + dstrect->h;
        if (x1 < x0)
            x1 = x0;
        if (y1 < y0)
            y1 = y0;
        *dstrect = (SDL_Rect){(Sint16)x0, (Sint16)y0, (Uint16)(x1 - x0), (Uint16)(y1 - y0)};
    }
    for (int y = y0; y < y1; y++)
    {
        Uint8 *row = (Uint8 *)dst->pixels + y * dst->pitch;
        if (dst->format->BitsPerPixel == 8)
            memset(row + x0, (int)color, x1 - x0);
        else
            for (int x = x0; x < x1; x++)
                ((Uint16 *)row)[x] = (Uint16)color;
    }
    return 0;
}

static const Uint16 *lut_of(SDL_PixelFormat *f)
{
    if (!f->lut_valid)
    {
        for (int i = 0; i < 256; i++)
            f->lut[i] = rgb565(f->palette->colors[i].r, f->palette->colors[i].g, f->palette->colors[i].b);
        f->lut_valid = 1;
    }
    return f->lut;
}

// a over b at alpha (0-255), RGB565 swapped
static inline Uint16 blend(Uint16 a, Uint16 b, int alpha)
{
    a = swap16(a), b = swap16(b);
    int r = ((a >> 11) * alpha + (b >> 11) * (255 - alpha)) / 255;
    int g = ((a >> 5 & 63) * alpha + (b >> 5 & 63) * (255 - alpha)) / 255;
    int bl = ((a & 31) * alpha + (b & 31) * (255 - alpha)) / 255;
    return swap16((Uint16)(r << 11 | g << 5 | bl));
}

// SDL 1.2's SDL_UpperBlit: the source rectangle clipped to the source, the destination to its clip rectangle;
// dstrect gets the rectangle drawn
int SDL_BlitSurface(SDL_Surface *src, SDL_Rect *srcrect, SDL_Surface *dst, SDL_Rect *dstrect)
{
    SDL_Rect none = {0, 0, 0, 0};
    if (!dstrect)
        dstrect = &none;
    int sx = 0, sy = 0, w = src->w, h = src->h, dx = dstrect->x, dy = dstrect->y;
    if (srcrect)
    {
        sx = srcrect->x, w = srcrect->w;
        if (sx < 0)
            w += sx, dx -= sx, sx = 0;
        if (src->w - sx < w)
            w = src->w - sx;
        sy = srcrect->y, h = srcrect->h;
        if (sy < 0)
            h += sy, dy -= sy, sy = 0;
        if (src->h - sy < h)
            h = src->h - sy;
    }
    const SDL_Rect *c = &dst->clip_rect;
    int d = c->x - dx;
    if (d > 0)
        w -= d, dx += d, sx += d;
    d = dx + w - c->x - c->w;
    if (d > 0)
        w -= d;
    d = c->y - dy;
    if (d > 0)
        h -= d, dy += d, sy += d;
    d = dy + h - c->y - c->h;
    if (d > 0)
        h -= d;
    if (w <= 0 || h <= 0)
    {
        dstrect->w = dstrect->h = 0;
        return 0;
    }
    *dstrect = (SDL_Rect){(Sint16)dx, (Sint16)dy, (Uint16)w, (Uint16)h};

    int keyed = (src->flags & SDL_SRCCOLORKEY) != 0;
    Uint32 key = src->format->colorkey;
    int sbpp = src->format->BitsPerPixel, dbpp = dst->format->BitsPerPixel;
    for (int y = 0; y < h; y++)
    {
        const Uint8 *s8 = (const Uint8 *)src->pixels + (sy + y) * src->pitch + sx * (sbpp / 8);
        Uint8 *d8 = (Uint8 *)dst->pixels + (dy + y) * dst->pitch + dx * (dbpp / 8);
        if (sbpp == 8 && dbpp == 16)
        {
            const Uint16 *lut = lut_of(src->format);
            Uint16 *o = (Uint16 *)d8;
            for (int x = 0; x < w; x++)
                if (!keyed || s8[x] != key)
                    o[x] = lut[s8[x]];
        }
        else if (sbpp == 16 && dbpp == 16)
        {
            const Uint16 *s = (const Uint16 *)s8;
            Uint16 *o = (Uint16 *)d8;
            int alpha = (src->flags & SDL_SRCALPHA) ? src->format->alpha : 255;
            for (int x = 0; x < w; x++)
                if (!keyed || s[x] != key)
                    o[x] = alpha == 255 ? s[x] : blend(s[x], o[x], alpha);
        }
        else if (sbpp == 8 && dbpp == 8)
        {
            for (int x = 0; x < w; x++)
                if (!keyed || s8[x] != key)
                    d8[x] = s8[x];
        }
        else
            return -1; // 16 to 8 bits: NXEngine doesn't
    }
    return 0;
}

// SDL 1.2's: a copy in the screen's format, 16 bits (only the tilesets ask for one: the star blocks are copied
// into them from a sprite sheet of other colours; the sheets stay 8-bit, half the memory); its colour key the
// key's colour
SDL_Surface *SDL_DisplayFormat(SDL_Surface *s)
{
    SDL_Surface *copy = new_surface(s->w, s->h, 16, NULL);
    if (!copy)
        return NULL;
    Uint32 flags = s->flags;
    s->flags &= ~(SDL_SRCCOLORKEY | SDL_SRCALPHA); // every pixel copied
    SDL_BlitSurface(s, NULL, copy, NULL);
    s->flags = flags;
    copy->flags = flags & (SDL_SRCCOLORKEY | SDL_SRCALPHA);
    copy->format->alpha = s->format->alpha;
    copy->format->colorkey = s->format->BitsPerPixel == 8 ? lut_of(s->format)[s->format->colorkey & 0xff]
                                                          : s->format->colorkey;
    return copy;
}

// The game's BMPs: 1, 4 or 8 bits a pixel, uncompressed, bottom-up or top-down; an 8-bit surface whose palette has
// the file's colours (SDL 1.2's ncolors: a colour key's SDL_MapRGB searches only those)
static Uint32 le32(const Uint8 *p) { return p[0] | p[1] << 8 | p[2] << 16 | (Uint32)p[3] << 24; }
SDL_Surface *SDL_LoadBMP(const char *file)
{
    FILE *f = fopen(port_path(file), "rb");
    if (!f)
        return NULL;
    SDL_Surface *s = NULL;
    Uint8 *buf = NULL;
    long size = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (size > 54 && fseek(f, 0, SEEK_SET) == 0 && (buf = malloc(size)) && fread(buf, size, 1, f) == 1 &&
        buf[0] == 'B' && buf[1] == 'M')
    {
        Uint32 off = le32(buf + 10), hsize = le32(buf + 14);
        int w = (int)le32(buf + 18), h = (int)le32(buf + 22), bpp = buf[28] | buf[29] << 8;
        Uint32 comp = le32(buf + 30), ncolors = hsize >= 36 && 14 + hsize <= (Uint32)size ? le32(buf + 46) : 0;
        int bottom_up = h > 0;
        if (h < 0)
            h = -h;
        if (!ncolors && bpp <= 8)
            ncolors = 1u << bpp;
        long stride = ((long)w * bpp + 31) / 32 * 4;
        if (comp == 0 && (bpp == 1 || bpp == 4 || bpp == 8) && w > 0 && h > 0 && ncolors <= 256 &&
            14 + hsize + ncolors * 4 <= (Uint32)size && off + stride * h <= (Uint32)size &&
            (s = new_surface(w, h, 8, NULL)))
        {
            SDL_Palette *p = s->format->palette;
            for (Uint32 i = 0; i < ncolors; i++) // BGRx
            {
                const Uint8 *c = buf + 14 + hsize + i * 4;
                p->colors[i] = (SDL_Color){c[2], c[1], c[0], 0};
            }
            p->ncolors = (int)ncolors;
            for (int y = 0; y < h; y++)
            {
                const Uint8 *row = buf + off + stride * (bottom_up ? h - 1 - y : y);
                Uint8 *out = (Uint8 *)s->pixels + y * s->pitch;
                for (int x = 0; x < w; x++)
                    out[x] = bpp == 8 ? row[x] : bpp == 4 ? (row[x >> 1] >> (x & 1 ? 0 : 4)) & 15
                                                          : (row[x >> 3] >> (7 - (x & 7))) & 1;
            }
        }
    }
    free(buf);
    fclose(f);
    return s;
}

// Key names for the options' key setup
char *SDL_GetKeyName(SDLKey key)
{
    static char name[8];
    switch (key)
    {
    case SDLK_UP: return (char *)"up";
    case SDLK_DOWN: return (char *)"down";
    case SDLK_LEFT: return (char *)"left";
    case SDLK_RIGHT: return (char *)"right";
    case SDLK_ESCAPE: return (char *)"escape";
    case SDLK_SPACE: return (char *)"space";
    case SDLK_RETURN: return (char *)"return";
    default:
        if (key >= SDLK_F1 && key <= SDLK_F12)
            snprintf(name, sizeof(name), "f%d", key - SDLK_F1 + 1);
        else if (key > 32 && key < 127)
            snprintf(name, sizeof(name), "%c", key);
        else
            snprintf(name, sizeof(name), "key %d", key);
        return name;
    }
}

// Audio: one device, S16 stereo at PORT_AUDIO_RATE
static struct
{
    void (*callback)(void *userdata, Uint8 *stream, int len);
    void *userdata;
    int open, playing;
} audio;
int SDL_OpenAudio(SDL_AudioSpec *desired, SDL_AudioSpec *obtained)
{
    if (audio.open || !desired || desired->freq != PORT_AUDIO_RATE || desired->format != AUDIO_S16 ||
        desired->channels != 2 || !desired->callback)
        return -1;
    if (obtained)
        *obtained = *desired;
    port_audio_lock();
    audio.callback = desired->callback, audio.userdata = desired->userdata, audio.open = 1;
    port_audio_unlock();
    return 0;
}
void SDL_PauseAudio(int pause_on)
{
    port_audio_lock();
    if (audio.open && !pause_on && !audio.playing)
        port_audio_start(PORT_AUDIO_RATE), audio.playing = 1;
    else if (audio.playing && pause_on)
        port_audio_stop(), audio.playing = 0;
    port_audio_unlock();
}
void SDL_CloseAudio(void)
{
    SDL_PauseAudio(1);
    port_audio_lock();
    audio.open = 0;
    port_audio_unlock();
}
void SDL_LockAudio(void) { port_audio_lock(); }
void SDL_UnlockAudio(void) { port_audio_unlock(); }
void SDL_MixAudio(Uint8 *dst, const Uint8 *src, Uint32 len, int volume)
{
    int16_t *d = (int16_t *)dst;
    const int16_t *s = (const int16_t *)src;
    for (Uint32 i = 0; i < len / 2; i++)
    {
        int v = d[i] + s[i] * volume / SDL_MIX_MAXVOLUME;
        d[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
    }
}
// The callback mixes into silence (SDL 1.2 clears the stream first)
void port_audio_mix(int16_t *stereo, int frames)
{
    memset(stereo, 0, (size_t)frames * 4);
    port_audio_lock();
    if (audio.playing)
        audio.callback(audio.userdata, (Uint8 *)stereo, frames * 4);
    port_audio_unlock();
}
