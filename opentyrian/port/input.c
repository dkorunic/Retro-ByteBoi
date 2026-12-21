// The ByteBoi's buttons as SDL key events (port/SDL.h): a change of the buttons held becomes key downs and ups of the
// keys they stand for, read by keyboard.c as from a keyboard. No key repeats, no modifiers (Alt+Return would be
// keyboard.c's full-screen toggle: B and C together must stay the sidekicks and Return).
//   D-pad: arrows   A: Space (fire; selects)   B: Left Ctrl + Left Alt (both sidekicks)
//   C (START): Return (rear weapon mode; selects)   C+B (MENU): Escape (game menu, back)
// C+Up (OPTION) is retro-go's options and C+A (SELECT) does nothing: the platform takes them.
#include "SDL.h"
#include "port.h"

static const struct { uint32_t key; SDL_Scancode code; } keymap[] = {
    {PORT_KEY_UP, SDL_SCANCODE_UP}, {PORT_KEY_DOWN, SDL_SCANCODE_DOWN}, {PORT_KEY_LEFT, SDL_SCANCODE_LEFT},
    {PORT_KEY_RIGHT, SDL_SCANCODE_RIGHT}, {PORT_KEY_A, SDL_SCANCODE_SPACE}, {PORT_KEY_B, SDL_SCANCODE_LCTRL},
    {PORT_KEY_B, SDL_SCANCODE_LALT}, {PORT_KEY_START, SDL_SCANCODE_RETURN}, {PORT_KEY_MENU, SDL_SCANCODE_ESCAPE},
};
#define KEYS (sizeof(keymap) / sizeof(*keymap))

// Pushed events (SDL_PushEvent) and the key changes not yet taken
static SDL_Event queue[16];
static int queue_head, queue_count;
static uint32_t buttons_seen;
static uint32_t ignored; // a virtual key's sources still held once it goes up: not pressed until released

int SDL_PushEvent(SDL_Event *event)
{
    if (queue_count == (int)(sizeof(queue) / sizeof(*queue)))
        return 0;
    queue[(queue_head + queue_count++) % (sizeof(queue) / sizeof(*queue))] = *event;
    return 1;
}

static void push_key(Uint32 type, SDL_Scancode code)
{
    SDL_Event ev = {.key = {.type = type, .timestamp = SDL_GetTicks(), .state = type == SDL_KEYDOWN}};
    ev.key.keysym.scancode = code;
    ev.key.keysym.sym = SDL_GetKeyFromScancode(code);
    SDL_PushEvent(&ev);
}

int SDL_PollEvent(SDL_Event *event)
{
    if (!queue_count)
    {
        uint32_t buttons = port_buttons();
        // C+B (MENU) stands for its sources while both are down: B released first left C, Return in the menu Escape
        // had just opened (Duke's port/input.c likewise)
        uint32_t down = buttons;
        if (down & PORT_KEY_SELECT) down |= PORT_KEY_START | PORT_KEY_A;
        if (down & PORT_KEY_MENU) down |= PORT_KEY_START | PORT_KEY_B;
        if (down & PORT_KEY_OPTION) down |= PORT_KEY_START | PORT_KEY_UP;
        ignored = (ignored | (down & ~buttons)) & down;
        buttons &= ~ignored;
        for (size_t i = 0; i < KEYS; i++) // ups first: a key's down and its sidekick's up in one poll
            if ((buttons_seen & ~buttons) & keymap[i].key)
                push_key(SDL_KEYUP, keymap[i].code);
        for (size_t i = 0; i < KEYS; i++)
            if ((buttons & ~buttons_seen) & keymap[i].key)
                push_key(SDL_KEYDOWN, keymap[i].code);
        buttons_seen = buttons;
    }
    if (!queue_count)
        return 0;
    if (event)
        *event = queue[queue_head];
    queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(*queue));
    queue_count--;
    return 1;
}
