// ccleste's PICO-8 calls (Celeste_P8_set_call_func) on port.h: replaces upstream's sdl12main.c. The game draws into
// the 128x128 frame in PICO-8's 16 colours, as sdl12main.c's pico8emu at its scale 1 (sprites and the map from
// gfx.bmp, text from font.bmp, colour 0 transparent, pal() remapping colours as they're drawn); the frame goes out at
// 30 FPS, PICO-8's. Buttons: the D-pad, A jump (PICO-8's Z), B dash (X), C pause (Escape). Without sdl12main.c's
// extras: save states (port/resume.c keeps one across a power-off), the screenshake toggle, full screen, TAS input.
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "celeste.h"
#include "port.h"
#include "tilemap.h"

#define FRAME_US (1000000 / 30)

static const uint8_t base_palette[16][3] = {
    {0x00, 0x00, 0x00}, {0x1d, 0x2b, 0x53}, {0x7e, 0x25, 0x53}, {0x00, 0x87, 0x51},
    {0xab, 0x52, 0x36}, {0x5f, 0x57, 0x4f}, {0xc2, 0xc3, 0xc7}, {0xff, 0xf1, 0xe8},
    {0xff, 0x00, 0x4d}, {0xff, 0xa3, 0x00}, {0xff, 0xec, 0x27}, {0x00, 0xe4, 0x36},
    {0x29, 0xad, 0xff}, {0x83, 0x76, 0x9c}, {0xff, 0x77, 0xa8}, {0xff, 0xcc, 0xaa},
};
static uint8_t pal_map[16]; // pal(a, b): colour a drawn as b
static uint8_t *frame;
static int camera_x, camera_y;

// The sheets as 8-bit colour indices (sdl12main.c's loadbmpscale at scale 1): gfx.bmp 128x64, font.bmp 128x85
typedef struct { int w, h; uint8_t *pix; } sheet_t;
static sheet_t gfx, font;

static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

// An uncompressed BMP of 1, 4 or 8 bits a pixel, as its palette indices (what SDL_LoadBMP gives an 8-bit surface)
static bool load_bmp(const char *dir, const char *name, sheet_t *s)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    uint8_t *file = NULL;
    long size = 0;
    if (f && fseek(f, 0, SEEK_END) == 0 && (size = ftell(f)) > 54 && fseek(f, 0, SEEK_SET) == 0 &&
        (file = malloc(size)) && fread(file, 1, size, f) != (size_t)size)
        size = 0;
    if (f)
        fclose(f);
    bool ok = false;
    if (file && size > 54 && file[0] == 'B' && file[1] == 'M')
    {
        uint32_t offset = le32(file + 10), w = le32(file + 18), h = le32(file + 22);
        int bpp = file[28] | file[29] << 8;
        uint32_t compression = le32(file + 30);
        bool top_down = (int32_t)h < 0;
        if (top_down)
            h = -(int32_t)h;
        uint32_t stride = (w * bpp + 31) / 32 * 4;
        if ((bpp == 1 || bpp == 4 || bpp == 8) && compression == 0 && w > 0 && w <= 1024 && h > 0 && h <= 1024 &&
            offset <= (uint32_t)size && stride * h <= (uint32_t)size - offset && (s->pix = malloc(w * h)))
        {
            s->w = w;
            s->h = h;
            for (uint32_t y = 0; y < h; y++)
            {
                const uint8_t *row = file + offset + (top_down ? y : h - 1 - y) * stride;
                for (uint32_t x = 0; x < w; x++)
                {
                    uint32_t bit = x * bpp;
                    s->pix[y * w + x] = row[bit / 8] >> (8 - bpp - bit % 8) & ((1 << bpp) - 1);
                }
            }
            ok = true;
        }
    }
    free(file);
    if (!ok)
        printf("Celeste: can't read %s\n", path);
    return ok;
}

static inline void plot(int x, int y, int col)
{
    if ((unsigned)x < PORT_WIDTH && (unsigned)y < PORT_HEIGHT)
        frame[y * PORT_WIDTH + x] = pal_map[col & 15];
}

static void rectfill(int x0, int y0, int x1, int y1, int col)
{
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= PORT_WIDTH) x1 = PORT_WIDTH - 1;
    if (y1 >= PORT_HEIGHT) y1 = PORT_HEIGHT - 1;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            frame[y * PORT_WIDTH + x] = pal_map[col & 15];
}

// An 8x8 cell of a sheet at (x, y), its colour 0 transparent; col >= 0 draws every other pixel in that colour (text)
static void blit(const sheet_t *s, int cell, int x, int y, int col, bool flipx, bool flipy)
{
    int sx = 8 * (cell % 16), sy = 8 * (cell / 16);
    if (!s->pix || sy + 8 > s->h || sx + 8 > s->w)
        return;
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++)
        {
            uint8_t p = s->pix[(sy + (flipy ? 7 - j : j)) * s->w + sx + (flipx ? 7 - i : i)];
            if (p)
                plot(x + i, y + j, col >= 0 ? col : p);
        }
}

static void print(const char *str, int x, int y, int col)
{
    for (; *str; str++, x += 4)
        blit(&font, *str & 0x7F, x, y, col, false, false);
}

// sdl12main.c's p8_line, without its clamp (against its scaled screen: no effect on what shows): the end point
// isn't drawn, as there
static void line(int x0, int y0, int x1, int y1, int col)
{
    int dx = abs(x1 - x0), dy = abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx - dy;
    while (x0 != x1 || y0 != y1)
    {
        plot(x0, y0, col);
        int e2 = 2 * err;
        if (e2 > -dy)
            err -= dy, x0 += sx;
        if (e2 < dx)
            err += dx, y0 += sy;
    }
}

static int tile_flags_of(int tile) { return tile >= 0 && tile < (int)sizeof(tile_flags) ? tile_flags[tile] : 0; }
static int tile_flag(int tile, int flag) { return (tile_flags_of(tile) & (1 << flag)) != 0; }

static int map_tile(int tx, int ty)
{
    return tx >= 0 && tx < 128 && ty >= 0 && ty < tilemap_length / 128 ? tilemap_data[tx + ty * 128] : 0;
}

static uint32_t p8_buttons; // btn(): bit 0 left, 1 right, 2 up, 3 down, 4 jump, 5 dash

static int pico8(CELESTE_P8_CALLBACK_TYPE call, ...)
{
    va_list args;
    int ret = 0;
    va_start(args, call);
#define INT_ARG() va_arg(args, int)
    switch (call)
    {
    case CELESTE_P8_MUSIC: { // music(index, fade, mask): the mask doesn't matter, music and sounds are apart
        int index = INT_ARG(), fade = INT_ARG();
        audio_music(index, fade);
        break;
    }
    case CELESTE_P8_SPR: { // spr(sprite, x, y, cols, rows, flipx, flipy): always one cell
        int sprite = INT_ARG(), x = INT_ARG(), y = INT_ARG();
        (void)INT_ARG(), (void)INT_ARG();
        int flipx = INT_ARG(), flipy = INT_ARG();
        if (sprite >= 0)
            blit(&gfx, sprite, x - camera_x, y - camera_y, -1, flipx, flipy);
        break;
    }
    case CELESTE_P8_BTN: {
        int b = INT_ARG();
        ret = b >= 0 && b <= 5 && (p8_buttons >> b & 1);
        break;
    }
    case CELESTE_P8_SFX:
        audio_sfx(INT_ARG());
        break;
    case CELESTE_P8_PAL: {
        int a = INT_ARG(), b = INT_ARG();
        if (a >= 0 && a < 16 && b >= 0 && b < 16)
            pal_map[a] = b;
        break;
    }
    case CELESTE_P8_PAL_RESET:
        for (int i = 0; i < 16; i++)
            pal_map[i] = i;
        break;
    case CELESTE_P8_CIRCFILL: { // as sdl12main.c: radii up to 3 as crosses of rectangles, larger ones by lines
        int cx = INT_ARG() - camera_x, cy = INT_ARG() - camera_y, r = INT_ARG(), col = INT_ARG();
        if (r <= 1)
        {
            rectfill(cx - 1, cy, cx + 1, cy, col);
            rectfill(cx, cy - 1, cx, cy + 1, col);
        }
        else if (r <= 2)
        {
            rectfill(cx - 2, cy - 1, cx + 2, cy + 1, col);
            rectfill(cx - 1, cy - 2, cx + 1, cy + 2, col);
        }
        else if (r <= 3)
        {
            rectfill(cx - 3, cy - 1, cx + 3, cy + 1, col);
            rectfill(cx - 1, cy - 3, cx + 1, cy + 3, col);
            rectfill(cx - 2, cy - 2, cx + 2, cy + 2, col);
        }
        else
        {
            int f = 1 - r, ddx = 1, ddy = -2 * r, x = 0, y = r;
            line(cx, cy - y, cx, cy + r, col);
            line(cx + r, cy, cx - r, cy, col);
            while (x < y)
            {
                if (f >= 0)
                    y--, ddy += 2, f += ddy;
                x++, ddx += 2, f += ddx;
                line(cx + x, cy + y, cx - x, cy + y, col);
                line(cx + x, cy - y, cx - x, cy - y, col);
                line(cx + y, cy + x, cx - y, cy + x, col);
                line(cx + y, cy - x, cx - y, cy - x, col);
            }
        }
        break;
    }
    case CELESTE_P8_PRINT: {
        const char *str = va_arg(args, const char *);
        int x = INT_ARG() - camera_x, y = INT_ARG() - camera_y, col = INT_ARG();
        if (!strcmp(str, "x+c")) // the title's PICO-8 keys (jump, dash) are A and B here, as upstream's 3DS build
            str = "a+b";
        print(str, x, y, col & 15);
        break;
    }
    case CELESTE_P8_RECTFILL: {
        int x0 = INT_ARG() - camera_x, y0 = INT_ARG() - camera_y, x1 = INT_ARG() - camera_x, y1 = INT_ARG() - camera_y;
        rectfill(x0, y0, x1, y1, INT_ARG());
        break;
    }
    case CELESTE_P8_LINE: {
        int x0 = INT_ARG() - camera_x, y0 = INT_ARG() - camera_y, x1 = INT_ARG() - camera_x, y1 = INT_ARG() - camera_y;
        line(x0, y0, x1, y1, INT_ARG());
        break;
    }
    case CELESTE_P8_MGET: {
        int tx = INT_ARG(), ty = INT_ARG();
        ret = map_tile(tx, ty);
        break;
    }
    case CELESTE_P8_CAMERA:
        camera_x = INT_ARG();
        camera_y = INT_ARG();
        break;
    case CELESTE_P8_FGET: {
        int tile = INT_ARG(), flag = INT_ARG();
        ret = tile_flag(tile, flag);
        break;
    }
    case CELESTE_P8_MAP: { // map(mx, my, tx, ty, mw, mh, mask), with sdl12main.c's reading of the mask
        int mx = INT_ARG(), my = INT_ARG(), tx = INT_ARG(), ty = INT_ARG(), mw = INT_ARG(), mh = INT_ARG();
        int mask = INT_ARG();
        for (int x = 0; x < mw; x++)
            for (int y = 0; y < mh; y++)
            {
                int tile = map_tile(x + mx, y + my);
                if (mask == 0 || (mask == 4 && tile_flags_of(tile) == 4) || tile_flag(tile, mask != 4 ? mask - 1 : mask))
                    blit(&gfx, tile, tx + x * 8 - camera_x, ty + y * 8 - camera_y, -1, false, false);
            }
        break;
    }
    }
#undef INT_ARG
    va_end(args);
    return ret;
}

void platform_camera(int32_t *x, int32_t *y, bool set)
{
    if (set)
        camera_x = *x, camera_y = *y;
    else
        *x = camera_x, *y = camera_y;
}

static int64_t next_frame_us; // when the next frame is due
void port_skip_time(void) { next_frame_us = 0; }

// The buttons as PICO-8's, and C's presses. A virtual key's sources still held once it goes up (C left from C+B,
// retro-go's menu) count only once released: the C left was a pause.
static bool read_buttons(void)
{
    static uint32_t ignored, held;
    uint32_t buttons = port_buttons(), down = buttons;
    if (down & PORT_KEY_SELECT) down |= PORT_KEY_START | PORT_KEY_A;
    if (down & PORT_KEY_MENU) down |= PORT_KEY_START | PORT_KEY_B;
    if (down & PORT_KEY_OPTION) down |= PORT_KEY_START | PORT_KEY_UP;
    ignored = (ignored | (down & ~buttons)) & down;
    buttons &= ~ignored;
    bool pause_pressed = (buttons & ~held & PORT_KEY_START) != 0;
    held = buttons;
    p8_buttons = (buttons & PORT_KEY_LEFT ? 1 : 0) | (buttons & PORT_KEY_RIGHT ? 2 : 0) |
                 (buttons & PORT_KEY_UP ? 4 : 0) | (buttons & PORT_KEY_DOWN ? 8 : 0) |
                 (buttons & PORT_KEY_A ? 16 : 0) | (buttons & PORT_KEY_B ? 32 : 0);
    return pause_pressed;
}

int celeste_main(int argc, char **argv)
{
    const char *data_dir = argc > 1 ? argv[1] : ".";
    frame = port_framebuffer();
    uint8_t rgb[256 * 3] = {0};
    memcpy(rgb, base_palette, sizeof(base_palette));
    port_set_palette(rgb);
    for (int i = 0; i < 16; i++)
        pal_map[i] = i;
    load_bmp(data_dir, "gfx.bmp", &gfx);
    load_bmp(data_dir, "font.bmp", &font);
    audio_load(data_dir);
    Celeste_P8_set_call_func(pico8);
    Celeste_P8_set_rndseed((unsigned)time(NULL) + (unsigned)(port_time_us() / 1000));
    Celeste_P8_init();
    bool resumed = resume_take(argc > 2 ? argv[2] : ".");
    printf("Celeste: ready\n");

    bool paused = false;
    while (1)
    {
        if (resumed) // the frame as it was at the power-off first, then on from the state stored after it
            resumed = false;
        else if (read_buttons())
        {
            paused = !paused;
            audio_pause(paused);
        }
        else if (paused) // sdl12main.c's box over the frame as it was
        {
            const int x0 = PORT_WIDTH / 2 - 3 * 4, y0 = 8;
            camera_x = camera_y = 0; // the game sets it again before drawing
            uint8_t saved[16];
            memcpy(saved, pal_map, sizeof(saved));
            for (int i = 0; i < 16; i++)
                pal_map[i] = i;
            rectfill(x0 - 1, y0 - 1, 6 * 4 + x0 + 1, 6 + y0 + 1, 6);
            rectfill(x0, y0, 6 * 4 + x0, 6 + y0, 0);
            print("paused", x0 + 1, y0 + 1, 7);
            memcpy(pal_map, saved, sizeof(saved));
        }
        else
        {
            Celeste_P8_update();
            Celeste_P8_draw();
        }
        port_present();
        port_game_loop();

        int64_t now = port_time_us();
        if (next_frame_us == 0 || now - next_frame_us > FRAME_US) // started, or held up: no catching up
            next_frame_us = now;
        next_frame_us += FRAME_US;
        if (next_frame_us > now)
            port_sleep_us((int)(next_frame_us - now));
    }
    return 0;
}
