// Host regression of the PS5 raw button mapping and action edge logic.
#include "SDL.h"
#include "input.h"
#include "game_engine.h"
#include <cassert>
#include <cstdio>

extern void check_joystick();
struct wait_for_button wait4b{};
static int result;
int *presult = &result;
void game_set_high_speed() {}
void game_set_normal_speed() {}
void run_script(int) {}

static void button(int index, bool down) {
    assert(SDL_JoystickSetVirtualButton(jinfo, index, down) == 0);
    check_joystick();
}

int main() {
    assert(SDL_Init(SDL_INIT_JOYSTICK) == 0);
    int device = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 17, 1);
    assert(device >= 0);
    jinfo = SDL_JoystickOpen(device);
    assert(jinfo);
    joystick = 1;
    input_set_default_buttons();
    assert(input_get_button_action(4) == ACTION_MAP);
    assert(input_get_button_action(5) == ACTION_MAP);
    for (int i = 0; i < 4; ++i) {
        const int expected[] = {ACTION_ATTACK, ACTION_MAGIC, ACTION_TALK, ACTION_INVENTORY};
        assert(input_get_button_action(i) == expected[i]);
    }
    check_joystick();
    button(4, true);
    assert(sjoy.button[ACTION_MAP] && sjoy.joybit[ACTION_MAP]);
    check_joystick();
    assert(!sjoy.button[ACTION_MAP] && sjoy.joybit[ACTION_MAP]);
    button(4, false);
    assert(!sjoy.joybit[ACTION_MAP]);
    button(4, true);
    assert(sjoy.button[ACTION_MAP]); // second click can close the map
    button(4, false);

    // Older saved mappings must not disable the newly supported button.
    input_set_button_action(4, ACTION_NOOP);
    button(4, true);
    assert(sjoy.button[ACTION_MAP]);
    assert(input_get_button_action(4) == ACTION_NOOP); // saved value untouched
    button(4, false);
    // A D-Mod's explicit mapping to another action is still respected.
    input_set_button_action(4, ACTION_BUTTON8);
    button(4, true);
    assert(sjoy.button[ACTION_BUTTON8] && !sjoy.button[ACTION_MAP]);
    button(4, false);

    // Existing map button, menu, attack, and directional inputs still work.
    button(5, true); assert(sjoy.button[ACTION_MAP]); button(5, false);
    button(6, true); assert(sjoy.button[ACTION_MENU]); button(6, false);
    button(0, true); assert(sjoy.button[ACTION_ATTACK]); button(0, false);
    button(11, true); assert(sjoy.upd && !sjoy.button[ACTION_MAP]); button(11, false);
    input_set_default_buttons();
    // Simultaneous map buttons are one logical action, not a double toggle.
    button(4, true); assert(sjoy.button[ACTION_MAP]);
    button(5, true); assert(!sjoy.button[ACTION_MAP] && sjoy.joybit[ACTION_MAP]);
    button(4, false); assert(sjoy.joybit[ACTION_MAP]);
    button(5, false); assert(!sjoy.joybit[ACTION_MAP]);
    SDL_JoystickClose(jinfo);
    SDL_JoystickDetachVirtual(device);
    SDL_Quit();
    puts("PASS: touchpad click, hold/release, legacy save mapping, explicit remap, existing controls");
}
