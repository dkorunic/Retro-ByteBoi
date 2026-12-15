/*
 * The engine's video and timer driver (display.h) on port.h, in place of chocolate_duke3D's SDL display.c, which
 * it follows: one 8-bit 320x200 mode, the frame drawn straight into the platform's buffer.
 *
 * "Build Engine & Tools" Copyright (c) 1993-1997 Ken Silverman
 * Ken Silverman's official web site: "http://www.advsys.net/ken"
 * See the included license file "BUILDLIC.TXT" for license info.
 * This file IS NOT A PART OF Ken Silverman's original release: it is derived from display.c, by Ryan C. Gordon and
 * Fabien Sanglard, modified for Retro-ByteBoi.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "platform.h"
#include "build.h"
#include "display.h"
#include "draw.h"
#include "engine.h"
#include "port.h"

int32_t xres, yres, bytesperline, imageSize, maxpages;
uint8_t *frameplace, *frameoffset;
uint8_t *screen, vesachecked;
int32_t buffermode, origbuffermode, linearmode;
uint8_t permanentupdate = 0, vgacompatible;
int32_t total_render_time = 1, total_rendered_frames = 0; // the game's frame rate display
static int32_t last_render_ticks;
static uint8_t palette63[256 * 4]; // as the engine set it: B, G, R, unused, 0-63
static uint8_t drawpixel_color;
uint8_t lastPalette[768]; // engine.c keeps a copy of the palette here, for display.c's debugging dumps

void *get_framebuffer(void)
{
    return port_framebuffer();
}

void _platform_init(int argc, char **argv, const char *title, const char *iconName)
{
    srand((unsigned)port_time_us());
}

void getvalidvesamodes(void)
{
    // The only mode: 320x200, the game's own and its HUD's layout. retro-go scales it to the screen.
    validmodecnt = 1;
    validmode[0] = 0;
    validmodexdim[0] = PORT_WIDTH;
    validmodeydim[0] = PORT_HEIGHT;
    vidoption = 1;
}

// display.c's init_new_res_vars()
int _setgamemode(uint8_t davidoption, int32_t daxdim, int32_t daydim)
{
    getvalidvesamodes();
    xdim = xres = PORT_WIDTH;
    ydim = yres = PORT_HEIGHT;
    bytesperline = PORT_WIDTH;
    imageSize = PORT_WIDTH * PORT_HEIGHT;
    maxpages = 1;
    vesachecked = 1;
    vgacompatible = 1;
    linearmode = 1;
    qsetmode = 200;
    activepage = visualpage = 0;
    frameoffset = frameplace = port_framebuffer();

    // Room for horizlookup and horizlookup2, as display.c
    free(horizlookup);
    free(horizlookup2);
    horizlookup = malloc(ydim * 4 * sizeof(int32_t));
    horizlookup2 = malloc(ydim * 4 * sizeof(int32_t));
    if (!horizlookup || !horizlookup2)
        Error(EXIT_FAILURE, "Out of memory for the video mode\n");

    for (int i = 0, j = 0; i <= ydim; i++, j += bytesperline)
        ylookup[i] = j;
    horizycent = (ydim * 4) >> 1;
    oxyaspect = oxdimen = oviewingrange = -1; // drawrooms recalculates its aspect
    setBytesPerLine(bytesperline);
    setview(0L, 0L, xdim - 1, ydim - 1);
    setbrightness(curbrightness, palette);
    if (searchx < 0)
    {
        searchx = halfxdimen;
        searchy = ydimen >> 1;
    }
    last_render_ticks = getticks();
    return 0;
}

void setvmode(int mode)
{
}

int VBE_setPalette(uint8_t *palettebuffer)
{
    uint8_t rgb[256 * 3];
    memcpy(palette63, palettebuffer, sizeof(palette63));
    for (int i = 0; i < 256; i++)
        for (int c = 0; c < 3; c++)
        {
            uint8_t v = palettebuffer[i * 4 + 2 - c] & 63;
            rgb[i * 3 + c] = v << 2 | v >> 4;
        }
    port_set_palette(rgb);
    return 1;
}

int VBE_getPalette(int32_t start, int32_t num, uint8_t *dapal)
{
    memcpy(dapal + start * 4, palette63 + start * 4, num * 4);
    return 1;
}

void _uninitengine(void)
{
}

// No mouse
int setupmouse(void)
{
    return 0;
}

void readmousexy(short *x, short *y)
{
    if (x)
        *x = 0;
    if (y)
        *y = 0;
}

void readmousebstatus(short *bstatus)
{
    if (bstatus)
        *bstatus = 0;
}

// No joystick: port/input.c sends the buttons as keys
void _joystick_init(void)
{
}

void _joystick_deinit(void)
{
}

int _joystick_update(void)
{
    return 0;
}

int _joystick_axis(int axis)
{
    return 0;
}

int _joystick_hat(int hat)
{
    return -1;
}

int _joystick_button(int button)
{
    return 0;
}

// printext256's, after each line of debug text (DNCOORDS, the cache list): nothing, the frame goes out whole at
// nextpage, which follows them all (a present here sent a whole frame per line)
void _updateScreenRect(int32_t x, int32_t y, int32_t w, int32_t h)
{
}

void _nextpage(void)
{
    _handle_events();
    port_present();

    uint32_t ticks = getticks();
    total_render_time = ticks - last_render_ticks;
    if (total_render_time > 1000)
    {
        total_rendered_frames = 0;
        total_render_time = 1;
        last_render_ticks = ticks;
    }
    total_rendered_frames++;
}

int screencapture(char *filename, uint8_t inverseit)
{
    return -1; // retro-go's menu has its own screenshot
}

uint8_t readpixel(uint8_t *location)
{
    return *location;
}

void drawpixel(uint8_t *location, uint8_t pixel)
{
    *location = pixel;
}

void setcolor16(uint8_t color)
{
    drawpixel_color = color;
}

void drawpixel16(int32_t offset)
{
    if (offset >= 0 && offset < imageSize)
        frameplace[offset] = drawpixel_color;
}

// The editor's 16-colour 2D mode: the game never enters it, but engine.c refers to these
void fillscreen16(int32_t input1, int32_t input2, int32_t input3)
{
}

void drawline16(int32_t XStart, int32_t YStart, int32_t XEnd, int32_t YEnd, uint8_t Color)
{
}

void clear2dscreen(void)
{
}

void _idle(void)
{
    _handle_events();
    port_sleep_us(1000);
}

void *_getVideoBase(void)
{
    return port_framebuffer();
}

void initkeys(void)
{
}

void uninitkeys(void)
{
}

// The timer: polled (sampletimer() advances totalclock), as display.c's, on port_time_us()
static int64_t timerfreq = 0;
static int32_t timerlastsample = 0;
static int timerticspersec = 0;
static void (*usertimercallback)(void) = NULL;

int TIMER_GetPlatformTicksInOneSecond(int64_t *t)
{
    *t = 1000;
    return 1;
}

void TIMER_GetPlatformTicks(int64_t *t)
{
    *t = port_time_us() / 1000;
}

void (*installusertimercallback(void (*callback)(void)))(void)
{
    void (*old)(void) = usertimercallback;
    usertimercallback = callback;
    return old;
}

int inittimer(int tickspersecond)
{
    int64_t t;
    if (timerfreq)
        return 0;
    TIMER_GetPlatformTicksInOneSecond(&t);
    timerfreq = t;
    timerticspersec = tickspersecond;
    TIMER_GetPlatformTicks(&t);
    timerlastsample = (int32_t)(t * timerticspersec / timerfreq);
    usertimercallback = NULL;
    return 0;
}

void uninittimer(void)
{
    timerfreq = 0;
    timerticspersec = 0;
}

void sampletimer(void)
{
    int64_t i;
    int32_t n;
    if (!timerfreq)
        return;
    TIMER_GetPlatformTicks(&i);
    n = (int32_t)(i * timerticspersec / timerfreq) - timerlastsample;
    if (n > 0)
    {
        totalclock += n;
        timerlastsample += n;
    }
    if (usertimercallback)
        for (; n > 0; n--)
            usertimercallback();
}

void port_skip_time(void)
{
    int64_t t;
    if (!timerfreq)
        return;
    TIMER_GetPlatformTicks(&t);
    timerlastsample = (int32_t)(t * timerticspersec / timerfreq);
}

uint32_t getticks(void)
{
    return (uint32_t)(port_time_us() / 1000);
}

int gettimerfreq(void)
{
    return timerticspersec;
}
