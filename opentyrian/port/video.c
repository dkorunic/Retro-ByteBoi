// video.h on port.h, in place of OpenTyrian's video.c and its scalers: the game's 320x200 8-bit surfaces, the frame
// shown as it is (the platform centres it) with the palette of the moment (palette.c's rgb_palette, which
// port/sdl.c's SDL_MapRGB makes 0xRRGGBB). No window: the display and scaler settings exist, one choice each.
#include <assert.h>
#include <stdlib.h>
#include "logging.h"
#include "opentyr.h"
#include "palette.h"
#include "port.h"
#include "video.h"
#include "video_scale.h"

_Static_assert(vga_width == PORT_WIDTH && vga_height == PORT_HEIGHT, "the game's frame is port.h's");

const char *const scaling_mode_names[ScalingMode_MAX] = {"Center", "Integer", "Fit 8:5", "Fit 4:3"};
int fullscreen_display = -1;
ScalingMode scaling_mode = SCALE_CENTER;
SDL_Surface *VGAScreen, *VGAScreenSeg, *VGAScreen2, *game_screen;
SDL_Window *main_window;
SDL_PixelFormat *main_window_tex_format;

uint scaler = 0;
const struct Scalers scalers[] = {{vga_width, vga_height, NULL, NULL, "None"}};
const uint scalers_count = 1;
void set_scaler_by_name(const char *name) {}
bool init_scaler(unsigned int new_scaler) { return new_scaler == 0; }
bool set_scaling_mode_by_name(const char *name) { return false; }
void video_on_win_resize(void) {}
void reinit_fullscreen(int new_display) {}
void toggle_fullscreen(void) {}

static SDL_Surface *new_screen(void)
{
    SDL_Surface *s = SDL_CreateRGBSurface(0, vga_width, vga_height, 8, 0, 0, 0, 0);
    if (!s)
    {
        logFatal("Out of memory for the screen");
        exit(EXIT_FAILURE);
    }
    return s;
}

void init_video(void)
{
    VGAScreen = VGAScreenSeg = new_screen();
    VGAScreen2 = new_screen();
    game_screen = new_screen();
    JE_clr256(VGAScreen);
}

void deinit_video(void)
{
    SDL_FreeSurface(VGAScreenSeg);
    SDL_FreeSurface(VGAScreen2);
    SDL_FreeSurface(game_screen);
    VGAScreen = VGAScreenSeg = VGAScreen2 = game_screen = NULL;
}

void JE_clr256(SDL_Surface *screen) { SDL_FillRect(screen, NULL, 0); }

void JE_showVGA(void)
{
    scale_and_render_screen(VGAScreen);
    present_screen();
}

// The frame to port.h's, and the palette if it changed (fades change it between frames)
void scale_and_render_screen(SDL_Surface *src)
{
    static Uint32 sent[256];
    static bool sent_any;
    assert(src->w == vga_width && src->h == vga_height && src->pitch == vga_width);
    memcpy(port_framebuffer(), src->pixels, vga_width * vga_height);
    if (!sent_any || memcmp(sent, rgb_palette, sizeof(sent)))
    {
        uint8_t rgb[256 * 3];
        for (int i = 0; i < 256; i++)
            rgb[3 * i] = rgb_palette[i] >> 16, rgb[3 * i + 1] = rgb_palette[i] >> 8, rgb[3 * i + 2] = rgb_palette[i];
        port_set_palette(rgb);
        memcpy(sent, rgb_palette, sizeof(sent));
        sent_any = true;
    }
}

void present_screen(void)
{
    port_present();
    port_game_loop();
}

// The screen is the frame: no mouse to map
void mapScreenPointToWindow(Sint32 *x, Sint32 *y) {}
void mapWindowPointToScreen(Sint32 *x, Sint32 *y) {}
void scaleWindowDistanceToScreen(Sint32 *x, Sint32 *y) {}
