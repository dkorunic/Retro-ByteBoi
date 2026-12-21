// The ByteBoi's buttons as SDL3 key events (port/SDL3/SDL.h): a change of the buttons held becomes key downs and ups
// of the keys they stand for, read by id_in.cpp as from a keyboard. No key repeats, no modifiers.
//   D-pad: arrows (move, turn)   A: Left Ctrl (fire; "yes")   B: Left Alt (strafe; "no")
//   C (START): Space and Return (open, use; menus select; Return ends the high score's name)
//   C+A (SELECT): next weapon (id_in.h's mouse-wheel key, KEYD_MWHEELDOWN; resume.cpp binds it)
//   C+B (MENU): Escape (the game's menu, back)
// C+Up (OPTION) is retro-go's options: the platform takes it.
#include "SDL3/SDL.h"
#include "port.h"

#define KEY_NEXT_WEAPON (0x80 + 0x6c) // id_in.h's KEYD_MWHEELDOWN

static const struct { uint32_t key; SDL_Keycode code; } keymap[] = {
    {PORT_KEY_UP, SDLK_UP}, {PORT_KEY_DOWN, SDLK_DOWN}, {PORT_KEY_LEFT, SDLK_LEFT}, {PORT_KEY_RIGHT, SDLK_RIGHT},
    {PORT_KEY_A, SDLK_LCTRL}, {PORT_KEY_B, SDLK_LALT}, {PORT_KEY_START, SDLK_SPACE}, {PORT_KEY_START, SDLK_RETURN},
    {PORT_KEY_SELECT, KEY_NEXT_WEAPON}, {PORT_KEY_MENU, SDLK_ESCAPE},
};
#define KEYS (sizeof(keymap) / sizeof(*keymap))

// Pushed events (SDL_PushEvent: the game's own) and the key changes not yet taken
static SDL_Event queue[32];
static int queue_head, queue_count;
static uint32_t buttons_seen;
static uint32_t ignored; // a virtual key's sources still held once it goes up: not pressed until released

bool SDL_PushEvent(SDL_Event *event)
{
    if (queue_count == (int)(sizeof(queue) / sizeof(*queue)))
        return false;
    queue[(queue_head + queue_count++) % (sizeof(queue) / sizeof(*queue))] = *event;
    return true;
}

static void push_key(Uint32 type, SDL_Keycode code)
{
    SDL_Event ev;
    SDL_zero(ev);
    ev.key.type = type;
    ev.key.timestamp = SDL_GetTicks() * 1000000;
    ev.key.key = code;
    ev.key.down = type == SDL_EVENT_KEY_DOWN;
    SDL_PushEvent(&ev);
}

bool SDL_PollEvent(SDL_Event *event)
{
    if (!queue_count)
    {
        uint32_t buttons = port_buttons();
        // A virtual key stands for its sources while they're down: C+B's B released first left C, a Space and
        // Return in the menu Escape had just opened (Duke's port/input.c likewise)
        uint32_t down = buttons;
        if (down & PORT_KEY_SELECT) down |= PORT_KEY_START | PORT_KEY_A;
        if (down & PORT_KEY_MENU) down |= PORT_KEY_START | PORT_KEY_B;
        if (down & PORT_KEY_OPTION) down |= PORT_KEY_START | PORT_KEY_UP;
        ignored = (ignored | (down & ~buttons)) & down;
        buttons &= ~ignored;
        for (size_t i = 0; i < KEYS; i++) // ups first
            if ((buttons_seen & ~buttons) & keymap[i].key)
                push_key(SDL_EVENT_KEY_UP, keymap[i].code);
        for (size_t i = 0; i < KEYS; i++)
            if ((buttons & ~buttons_seen) & keymap[i].key)
                push_key(SDL_EVENT_KEY_DOWN, keymap[i].code);
        buttons_seen = buttons;
    }
    if (!queue_count)
        return false;
    if (event)
        *event = queue[queue_head];
    queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(*queue));
    queue_count--;
    return true;
}
