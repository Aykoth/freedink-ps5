// Two or more signed-in users: the game follows the pad that is used.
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
static SDL_Joystick *pad(int device) { return SDL_JoystickOpen(device); }
static void frames(int n) { while (n--) check_joystick(); }
static bool attack(SDL_Joystick *p) {
    SDL_JoystickSetVirtualButton(p, 0, 1); check_joystick(); check_joystick();
    const bool on = sjoy.joybit[ACTION_ATTACK];
    SDL_JoystickSetVirtualButton(p, 0, 0); frames(2);
    return on && !sjoy.joybit[ACTION_ATTACK];
}
int main() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    assert(SDL_InitSubSystem(SDL_INIT_JOYSTICK) == 0);
    input_init(); input_set_default_buttons();
    const int start = SDL_NumJoysticks();
    frames(3);                                    // nobody there: no crash
    const int a = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 17, 1); assert(a >= 0);
    SDL_Joystick *first = pad(a); frames(70);     // signs in after the start
    assert(attack(first));
    const int b = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 17, 1); assert(b >= 0);
    SDL_Joystick *second = pad(b); frames(70);
    assert(attack(first)); assert(jinfo == first);
    assert(attack(second)); assert(jinfo == second);
    assert(attack(first)); assert(jinfo == first);
    SDL_JoystickSetVirtualAxis(second, 0, 30000); frames(2);
    assert(jinfo == second && sjoy.right); SDL_JoystickSetVirtualAxis(second, 0, 0); frames(2);
    SDL_JoystickDetachVirtual(b); frames(3);      // the user in use signs out
    assert(jinfo != second && attack(first));
    SDL_JoystickDetachVirtual(a); frames(3);
    const int c = SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER, 6, 17, 1); assert(c >= 0);
    SDL_Joystick *third = pad(c); frames(70); assert(attack(third));
    SDL_JoystickClose(first); SDL_JoystickClose(second); SDL_JoystickClose(third);
    input_quit(); SDL_Quit();
    printf("PASS: two pads, late sign-in, sign-out, stick (%d real pads here)\n", start);
}
