// The ByteBoi's buttons as the PC keyboard keys of Duke3D's default bindings (DOS scancodes into the game's
// keyhandler(), as display.c sent SDL's keys). In the game:
//   Up/Down move, Left/Right turn, A fire, B held: strafe with Left/Right, jump with Up, crouch with Down,
//   C open/use, C+A next weapon, C+B menu (Escape), C+Down use the inventory item, C+Left/Right choose it.
// In the menus and on the title screens: the arrows, A Enter, B Escape, C Enter.
// C+Up and a held C+B are retro-go's (the platform's port_buttons() handles them).
#include <stdbool.h>
#include "duke3d.h"
#include "display.h"
#include "port.h"

// DOS set 1 scancodes; 0xE0xx are extended (sent as 0xE0, then xx)
enum {
    SC_ESCAPE = 0x01, SC_LBRACKET = 0x1A, SC_RBRACKET = 0x1B, SC_ENTER = 0x1C, SC_LCTRL = 0x1D, SC_A = 0x1E,
    SC_QUOTE = 0x28, SC_Z = 0x2C, SC_LALT = 0x38, SC_SPACE = 0x39,
    SC_UP = 0xE048, SC_LEFT = 0xE04B, SC_RIGHT = 0xE04D, SC_DOWN = 0xE050,
};
#define MAX_KEYS 12

static unsigned lastkey;

uint8_t _readlastkeyhit(void)
{
    return lastkey;
}

static void send_key(unsigned scancode, bool down)
{
    if (scancode > 0xFF)
    {
        lastkey = 0xE0;
        keyhandler();
    }
    lastkey = (scancode & 0x7F) | (down ? 0 : 0x80);
    keyhandler();
}

// The keys held for these buttons, in keys[]; returns how many
static int map_buttons(uint32_t b, bool menu, unsigned *keys)
{
    int n = 0;
    if (menu)
    {
        if (b & PORT_KEY_UP) keys[n++] = SC_UP;
        if (b & PORT_KEY_DOWN) keys[n++] = SC_DOWN;
        if (b & PORT_KEY_LEFT) keys[n++] = SC_LEFT;
        if (b & PORT_KEY_RIGHT) keys[n++] = SC_RIGHT;
        if (b & (PORT_KEY_A | PORT_KEY_START)) keys[n++] = SC_ENTER;
        if (b & (PORT_KEY_B | PORT_KEY_MENU)) keys[n++] = SC_ESCAPE;
        return n;
    }
    if (b & PORT_KEY_START) // C with a direction (no virtual key of retro-go's): the inventory, else C alone: open
    {
        keys[n++] = (b & PORT_KEY_DOWN) ? SC_ENTER : (b & PORT_KEY_LEFT) ? SC_LBRACKET
                                                  : (b & PORT_KEY_RIGHT) ? SC_RBRACKET : SC_SPACE;
        b &= ~(PORT_KEY_DOWN | PORT_KEY_LEFT | PORT_KEY_RIGHT);
    }
    if (b & PORT_KEY_B)
    {
        keys[n++] = SC_LALT;
        if (b & PORT_KEY_UP) keys[n++] = SC_A;
        if (b & PORT_KEY_DOWN) keys[n++] = SC_Z;
        b &= ~(PORT_KEY_UP | PORT_KEY_DOWN);
    }
    if (b & PORT_KEY_UP) keys[n++] = SC_UP;
    if (b & PORT_KEY_DOWN) keys[n++] = SC_DOWN;
    if (b & PORT_KEY_LEFT) keys[n++] = SC_LEFT;
    if (b & PORT_KEY_RIGHT) keys[n++] = SC_RIGHT;
    if (b & PORT_KEY_A) keys[n++] = SC_LCTRL;
    if (b & PORT_KEY_SELECT) keys[n++] = SC_QUOTE;
    if (b & PORT_KEY_MENU) keys[n++] = SC_ESCAPE;
    return n;
}

static bool contains(const unsigned *keys, int n, unsigned key)
{
    for (int i = 0; i < n; i++)
        if (keys[i] == key)
            return true;
    return false;
}

void _handle_events(void)
{
    static unsigned held[MAX_KEYS];
    static int nheld;
    static bool was_menu;
    static uint32_t ignored; // held across a switch between the menus and the game: not pressed in the other
    unsigned keys[MAX_KEYS];
    int gm = ps[myconnectindex].gm;
    bool menu = (gm & MODE_MENU) || !(gm & MODE_GAME);
    uint32_t buttons = port_buttons();
    // A virtual key (C+A, C+B, C+Up) stands for its sources while both are down: a source still held once the other
    // goes up was held across the switch too (else C left from C+B's Escape was Enter in the menu it had just opened)
    uint32_t down = buttons;
    if (down & PORT_KEY_SELECT) down |= PORT_KEY_START | PORT_KEY_A;
    if (down & PORT_KEY_MENU) down |= PORT_KEY_START | PORT_KEY_B;
    if (down & PORT_KEY_OPTION) down |= PORT_KEY_START | PORT_KEY_UP;
    if (menu != was_menu)
        ignored = down;
    was_menu = menu;
    ignored &= down;
    int n = map_buttons(buttons & ~ignored, menu, keys);

    // Releases first: a key that changes meaning (C: open, then C+Down: inventory) is up before the next is down
    for (int i = 0; i < nheld; i++)
        if (!contains(keys, n, held[i]))
            send_key(held[i], false);
    for (int i = 0; i < n; i++)
        if (!contains(held, nheld, keys[i]))
            send_key(keys[i], true);
    memcpy(held, keys, sizeof(keys));
    nheld = n;
}
