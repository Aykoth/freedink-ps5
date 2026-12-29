// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_HD_INTERFACE
#include "quick_save.h"
#include "dinkc.h"
#include "game_choice.h"
#include "game_engine.h"
#include "game_state.h"
#include "hd_controller.h"
#include "input.h"
#include "live_screen.h"
#include "live_sprites_manager.h"
#include "log.h"
#include "paths.h"
#include "savegame.h"
#include "sfx.h"
#include "status.h"
#include "text.h"
#include "freedink.h"
#include <cstdio>
#include <cstring>

static void load_directly();
namespace {
// Raw buttons of the PS5's SDL driver.
const Uint32 L3 = 1u << 7, R3 = 1u << 8;
const Uint32 HOLD = 500, PATIENCE = 1500;    // ms; a swing or a push may end while the button is held
Uint32 held_since = 0, wait_until = 0;
bool spent = false, save_wanted = false;

void tell(const char *words) {
    char text[200];
    snprintf(text, sizeof text, "`%%%s", words);
    say_text_xy(text, 1, 30, 0);
}
const char *script_name(int script) {
    return script > 0 && script < MAX_SCRIPTS && rinfo[script] && rinfo[script]->name ? rinfo[script]->name : "";
}
int global(const char *name) {
    for (int i = 1; i < MAX_VARS; i++)
        if (play.var[i].active && !play.var[i].scope && !SDL_strcasecmp(play.var[i].name, name)) return play.var[i].var;
    return 0;
}
bool playing() { return spr[1].active && spr[1].brain == 1; }
// The moments in which the pause menu could be opened too.
bool free_to_act() {
    return playing() && !spr[1].freeze && !spr[1].nocontrol && !game_choice.active && !showb.active && !bow.active &&
        !wait4b.active && !show_inventory && !process_warp && !transition_in_progress && *plife > 0;
}
// A locked screen is a fight that must be finished. cam_timer: Mystery Island's save machine refuses then as well,
// because its countdown does not survive a load.
bool may_save() { return free_to_act() && !screenlock && global("&cam_timer") <= 0; }

// Answers the open list. True when it was one.
bool answer(int value) {
    if (!game_choice.active) return false;
    const int script = game_choice.script;
    game_choice_stop();
    *presult = value;
    run_script(script);
    return true;
}
bool slots_open() { return game_choice.active && game_choice.last >= 10 && !SDL_strncmp(game_choice.line[1], "Slot ", 5); }

void save_now() {
    const int previous = last_saved_game;
    last_saved_game = 0;
    save_game(QUICK_SLOT);
    const bool ok = last_saved_game == QUICK_SLOT;    // set only after the file is complete
    if (!ok) last_saved_game = previous;
    if (ok) SoundPlayEffect(18, 22050, 0, 0, 0);
    tell(ok ? "Quick save done" : "The quick save failed");
}
void load_now() {
    // The quest's own pause script first: it also puts back Dink's movements, which differ between weapons.
    const int script = load_script("escape", 1000);
    if (script && locate(script, (char *)"MAIN")) {
        run_script(script);
        if (game_choice.active && game_choice.script == script && !SDL_strcasecmp(game_choice.line[1], "Load a previously saved game")) {
            quick_load_from_menu();
            return;
        }
    }
    load_directly();
}
}
// Without the quest's script: whatever list is open goes away.
static void load_directly() {
    if (game_choice.active) game_choice_stop();
    kill_all_scripts_for_real();
    const bool ok = load_game(QUICK_SLOT);
    *pupdate_status = 1;
    draw_status_all();
    tell(ok ? "Quick save loaded" : "The quick save could not be loaded");
}

bool quick_exists() {
    FILE *f = paths_savegame_fopen(QUICK_SLOT, "rb");
    if (f) fclose(f);
    return f != nullptr;
}
void quick_save_soon() { save_wanted = true; wait_until = SDL_GetTicks() + PATIENCE; }
void quick_load_from_menu() {
    if (SDL_strcasecmp(game_choice.line[1], "Load a previously saved game")) { load_directly(); return; }
    answer(1);
    if (slots_open()) answer(QUICK_SLOT);
    if (game_choice.active) { load_directly(); return; }    // an add-on's own way of asking
    if (!game_choice.active) tell("Quick save loaded");
}

void quick_tick() {
    const Uint32 now = SDL_GetTicks(), keys = hd_physical_held & (L3 | R3);
    if (save_wanted && !game_choice.active) {
        if (may_save()) { save_wanted = false; save_now(); }
        else if (SDL_TICKS_PASSED(now, wait_until)) { save_wanted = false; if (playing()) tell("You can't save right now"); }
    }
    if (keys != L3 && keys != R3) { held_since = 0; spent = false; return; }
    if (!held_since) held_since = now ? now : 1;
    if (spent || now - held_since < HOLD) return;
    // An add-on's title screen: its list of saves is open.
    if (keys == R3 && slots_open() && !SDL_strncasecmp(script_name(game_choice.script), "start", 5)) {
        spent = true;
        if (quick_exists()) answer(QUICK_SLOT);
        return;
    }
    if (!playing() || game_choice.active) return;
    const bool ready = keys == L3 ? may_save() : free_to_act();
    if (!ready && now - held_since < HOLD + PATIENCE) return;
    spent = true;
    if (!ready) tell(keys == L3 ? "You can't save right now" : "You can't load right now");
    else if (keys == L3) save_now();
    else if (!quick_exists()) tell("There is no quick save yet");
    else load_now();
}
#endif
