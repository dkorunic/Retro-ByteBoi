// The ByteBoi's buttons as SDL 1.2 key events (port/SDL/SDL.h): a change of the buttons held becomes key downs and
// ups of the keys they stand for, NXEngine's default keyboard map (input.cpp). No key repeats, no modifiers.
//   D-pad: arrows (move, look up, interact down)   A: Z (jump; menus' choice)   B: X (fire; menus' back)
//   C (START) tapped, alone: Q (inventory), sent as C goes up, held one tick
//   C+Left / C+Right: A / S (previous / next weapon)   C+Down: W (map system)
//   C+A (SELECT): S (next weapon)   C+B (MENU): Escape (NXEngine's pause screen)
//   On the pause screen A, B and MENU: F1 (resume). Its others are left off: Escape quits the game (retro-go's
//   menu, MENU held, quits), F2 resets to the title, losing the game since its save, F3 the options.
// C+Up (OPTION) is retro-go's options: the platform takes it.
#include "SDL/SDL.h"
#include "port.h"

static const struct
{
    uint32_t button;
    SDLKey key, with_c; // alone, and while C is held
} keymap[] = {
    {PORT_KEY_UP, SDLK_UP, SDLK_UP},       {PORT_KEY_DOWN, SDLK_DOWN, SDLK_w},  {PORT_KEY_LEFT, SDLK_LEFT, SDLK_a},
    {PORT_KEY_RIGHT, SDLK_RIGHT, SDLK_s},  {PORT_KEY_A, SDLK_z, SDLK_z},        {PORT_KEY_B, SDLK_x, SDLK_x},
    {PORT_KEY_SELECT, SDLK_s, SDLK_s},     {PORT_KEY_MENU, SDLK_ESCAPE, SDLK_ESCAPE},
};
#define KEYS (sizeof(keymap) / sizeof(*keymap))
#define VIRTUAL (PORT_KEY_SELECT | PORT_KEY_MENU | PORT_KEY_OPTION)

static SDL_Event queue[32];
static int queue_head, queue_count;
static uint32_t buttons_seen;
static uint32_t ignored;     // a virtual key's sources still held once it goes up: not pressed until released
static SDLKey sent[KEYS];    // the key each button's press sent (its release sends the same one up)
static int c_alone, q_down;  // C pressed alone and nothing joined it yet; the inventory key down, up at the next poll
static int round_open;       // the buttons read, their events not all taken: the game's poll loop runs until a 0

// C then Up opened retro-go's options (OPTION, which the platform takes: no round saw it); C held when it closed is no
// tap either
void port_input_menu_closed(void) { c_alone = 0; }

static void push_key(Uint8 type, SDLKey key)
{
    if (queue_count == (int)(sizeof(queue) / sizeof(*queue)))
        return;
    SDL_Event *ev = &queue[(queue_head + queue_count++) % (sizeof(queue) / sizeof(*queue))];
    memset(ev, 0, sizeof(*ev));
    ev->key.type = type;
    ev->key.state = type == SDL_KEYDOWN;
    ev->key.keysym.sym = key;
}

int SDL_PollEvent(SDL_Event *event)
{
    // One read of the buttons a round, ended by a 0: input_poll loops until then, and a second read in the same
    // round sent the inventory key's up with its down (no press seen)
    if (!queue_count && round_open)
    {
        round_open = 0;
        return 0;
    }
    if (!queue_count)
    {
        round_open = 1;
        uint32_t buttons = port_buttons();
        // A virtual key stands for its sources while they're down: C+B's B released first left C, an inventory in
        // the pause menu Escape had just opened (Duke's port/input.c likewise)
        uint32_t down = buttons;
        if (down & PORT_KEY_SELECT) down |= PORT_KEY_START | PORT_KEY_A;
        if (down & PORT_KEY_MENU) down |= PORT_KEY_START | PORT_KEY_B;
        if (down & PORT_KEY_OPTION) down |= PORT_KEY_START | PORT_KEY_UP;
        ignored = (ignored | (down & ~buttons)) & down;
        buttons &= ~ignored;
        if (q_down)
            push_key(SDL_KEYUP, SDLK_q), q_down = 0;
        for (size_t i = 0; i < KEYS; i++) // ups first
            if ((buttons_seen & ~buttons) & keymap[i].button && sent[i])
                push_key(SDL_KEYUP, sent[i]), sent[i] = SDLK_UNKNOWN;
        // C up: a tap if nothing joined it (a combination that became a virtual key took C away: not a tap)
        if ((buttons_seen & ~buttons) & PORT_KEY_START && c_alone && !(buttons & VIRTUAL))
            push_key(SDL_KEYDOWN, SDLK_q), q_down = 1;
        if ((buttons & ~buttons_seen) & PORT_KEY_START)
            c_alone = !(buttons & ~PORT_KEY_START);
        for (size_t i = 0; i < KEYS; i++)
            if ((buttons & ~buttons_seen) & keymap[i].button)
            {
                if (port_pause_screen() && keymap[i].button & (PORT_KEY_A | PORT_KEY_B | PORT_KEY_MENU))
                    sent[i] = SDLK_F1;
                else
                    sent[i] = buttons & PORT_KEY_START ? keymap[i].with_c : keymap[i].key;
                c_alone = 0;
                push_key(SDL_KEYDOWN, sent[i]);
            }
        buttons_seen = buttons;
    }
    if (!queue_count)
        return round_open = 0;
    if (event)
        *event = queue[queue_head];
    queue_head = (queue_head + 1) % (sizeof(queue) / sizeof(*queue));
    queue_count--;
    return 1;
}
