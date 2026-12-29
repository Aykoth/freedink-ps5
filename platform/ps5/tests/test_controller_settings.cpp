// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the actual PS5 input polling, choice handling and profile code
// on an SDL virtual joystick, without game data or a console.
#include "SDL.h"
#include "input.h"
#include "game_engine.h"
#include "game_choice.h"
#include "freedink.h"
#include "gfx_fonts.h"
#include "dinkc.h"
#include "hd_controller.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "live_sprites_manager.h"
// Reopening the pause script after Circle is not exercised here.
void kill_script(int) {}
int load_script(char*, int) { return 0; }
int locate(int, char*) { return 0; }
struct sp spr[MAX_SPRITES_AT_ONCE];

extern void check_joystick();
struct wait_for_button wait4b{};
struct show_bmp showb{};
int show_inventory=0;
struct player_info play{};
struct refinfo *rinfo[MAX_SCRIPTS]={};
Uint32 thisTickCount=0;
static int result=0, ran=0;
int *presult=&result;
static const char *campaign="/data/freedink/dink";
const char *paths_getdmoddir() {return campaign;}
void game_set_high_speed() {}
void game_set_normal_speed() {}
void run_script(int script) {ran=script;}
int SoundPlayEffect(int,int,int,int,int) {return 0;}
int print_text_wrap(char *,rect *,int,int,FONT_TYPE) {return 16;}

static const int actions[]={ACTION_ATTACK,ACTION_MAGIC,ACTION_TALK,ACTION_INVENTORY,ACTION_MAP};
static void defaults() {
    for(int row=0;row<5;++row) assert(hd_controller_button(row)==row);
}
static void verify() {
    unsigned seen=0;
    for(int row=0;row<5;++row) {
        int raw=hd_controller_button(row);
        assert(raw>=0 && raw<5 && !(seen&(1u<<raw)));
        seen|=1u<<raw;
        assert(input_get_button_action(raw)==actions[row]);
    }
    assert(input_get_button_action(6)==ACTION_MENU);
}
static void button(int raw,bool pressed) {
    assert(SDL_JoystickSetVirtualButton(jinfo,raw,pressed)==0);
    check_joystick();
}
static void choice(int count,const char *script,const char *last) {
    static struct refinfo info{};
    info.name=const_cast<char *>(script);
    rinfo[1]=&info;
    game_choice_clear();
    game_choice_start(1,count);
    game_choice.newy=-5000;
    for(int i=1;i<=count;++i) {
        strcpy(game_choice.line[i],"Choice");
        game_choice.line_return[i]=i;
    }
    strcpy(game_choice.line[count],last);
    result=ran=0;
}
static void write_raw(const char *path,const char *data,size_t n) {
    FILE *f=fopen(path,"wb");
    assert(f && fwrite(data,1,n,f)==n && fclose(f)==0);
}

int main(int argc,char **argv) {
    assert(argc==2);
    const char *path=argv[1];
    assert(SDL_Init(SDL_INIT_JOYSTICK)==0);
    int device=SDL_JoystickAttachVirtual(SDL_JOYSTICK_TYPE_GAMECONTROLLER,6,17,1);
    assert(device>=0 && (jinfo=SDL_JoystickOpen(device)));
    joystick=1;
    input_set_default_buttons();
    hd_controller_load(path);
    defaults();verify();

    // Every direct physical assignment swaps exactly the affected rows.
    for(int row=0;row<5;++row) {
        assert(hd_controller_restore(path));
        for(int target=0;target<5;++target) {
            int before[5];
            for(int i=0;i<5;++i) before[i]=hd_controller_button(i);
            assert(hd_controller_assign_row(row,target,path));
            for(int i=0;i<5;++i)
                assert(hd_controller_button(i)==(i==row?target:(before[i]==target?before[row]:before[i])));
            verify();
        }
    }
    assert(!hd_controller_assign_row(5,1,path));
    assert(!hd_controller_assign_row(0,6,path));
    assert(hd_controller_restore(path));
    assert(hd_controller_assign_row(0,1,path));
    assert(hd_controller_button(0)==1 && hd_controller_button(1)==0);
    std::string missing=std::string(path)+"/missing";
    assert(!hd_controller_assign_row(0,2,missing.c_str()));
    assert(hd_controller_button(0)==1);
    // The legacy pause-menu mapper uses the same exact assignment operation.
    assert(!hd_controller_assign(6,ACTION_ATTACK,path));
    assert(!hd_controller_assign(0,ACTION_MENU,path));
    assert(hd_controller_assign(4,ACTION_ATTACK,path));
    assert(hd_controller_button(0)==4 && hd_controller_button(4)==1);
    verify();
    puts("PASS: direct assignment, swap, legacy mapper, reserved controls, failed-write rollback");

    // Drive the actual capture state machine using the physical SDL edges.
    HdGamepadCapture capture;
    auto poll=[&](){return capture.update(hd_physical_held,hd_physical_pressed,false,path);};
    assert(hd_controller_restore(path));
    button(0,true);assert(hd_cross_pressed);
    capture.begin(4); // Cross selects the Map row; do not capture this press.
    assert(poll()==HdCaptureResult::Waiting);
    check_joystick();assert(poll()==HdCaptureResult::Waiting);
    defaults();
    button(0,false);assert(poll()==HdCaptureResult::Waiting);
    assert(capture.active() && !capture.waiting_release);
    button(0,true);assert(poll()==HdCaptureResult::Assigned);
    assert(!capture.active() && hd_controller_button(4)==0 && hd_controller_button(0)==4);
    verify();button(0,false);
    puts("PASS: Map -> Cross swaps Attack -> Touchpad, opening Cross cannot self-bind");

    capture.begin(0);
    assert(poll()==HdCaptureResult::Waiting);
    button(7,true);assert(poll()==HdCaptureResult::Rejected && capture.active());
    button(7,false);assert(poll()==HdCaptureResult::Waiting);
    button(13,true);assert(poll()==HdCaptureResult::Rejected);
    button(13,false);assert(poll()==HdCaptureResult::Waiting);
    assert(SDL_JoystickSetVirtualButton(jinfo,0,1)==0);
    assert(SDL_JoystickSetVirtualButton(jinfo,1,1)==0);
    check_joystick();assert(poll()==HdCaptureResult::Rejected);
    assert(SDL_JoystickSetVirtualButton(jinfo,0,0)==0);
    assert(SDL_JoystickSetVirtualButton(jinfo,1,0)==0);
    check_joystick();assert(poll()==HdCaptureResult::Waiting);
    assert(hd_controller_button(0)==4);
    button(6,true);assert(poll()==HdCaptureResult::Cancelled && !capture.active());
    button(6,false);assert(hd_controller_button(0)==4);
    puts("PASS: unsupported buttons/chords rejected; Options cancels without changing profile");

    capture.begin(0);
    assert(poll()==HdCaptureResult::Waiting);
    button(1,true);assert(poll()==HdCaptureResult::Assigned);
    assert(hd_controller_button(0)==1 && hd_controller_button(1)==4);
    button(1,false);verify();
    capture.begin(2);
    assert(poll()==HdCaptureResult::Waiting);
    button(4,true);
    assert(capture.update(hd_physical_held,hd_physical_pressed,false,missing.c_str())==HdCaptureResult::SaveFailed);
    assert(hd_controller_button(2)==2);button(4,false);
    puts("PASS: Circle is assignable during capture; save failure leaves settings intact");
    assert(hd_controller_restore(path));
    assert(hd_controller_assign_row(0,1,path));

    // Reload from disk; repeat the profile application used by the actual
    // default reset and savegame loader.
    hd_controller_load(path);
    verify();
    assert(hd_controller_button(0)==1);
    input_set_default_buttons();
    verify();
    input_set_button_action(0,ACTION_ATTACK);
    input_set_button_action(1,ACTION_MAGIC);
    input_set_button_action(4,ACTION_NOOP);
    hd_controller_apply();
    verify();
    puts("PASS: persisted remap overrides old base-game save bindings and reset");

    // Remapped game actions and fixed physical menu edges are independent.
    check_joystick();
    button(0,true);
    assert(sjoy.button[ACTION_MAGIC] && !sjoy.button[ACTION_ATTACK] && hd_cross_pressed);
    check_joystick();
    assert(!hd_cross_pressed && sjoy.joybit[ACTION_MAGIC]);
    button(0,false);
    button(1,true);
    assert(sjoy.button[ACTION_ATTACK] && !sjoy.button[ACTION_MAGIC] && hd_circle_pressed);
    button(1,false);
    button(6,true);
    assert(hd_options_pressed && sjoy.button[ACTION_MENU]);
    button(6,false);
    button(11,true);assert(sjoy.upd);button(11,false);
    assert(SDL_JoystickSetVirtualAxis(jinfo,0,25000)==0);
    check_joystick(); assert(sjoy.rightd);
    assert(SDL_JoystickSetVirtualAxis(jinfo,0,0)==0);
    check_joystick();
    // The map closes while its button is held: no magic until that button is pressed again.
    showb.active=1; button(0,true); showb.active=0;
    check_joystick(); assert(!sjoy.joybit[ACTION_MAGIC] && !sjoy.button[ACTION_MAGIC]);
    check_joystick(); assert(!sjoy.joybit[ACTION_MAGIC]);
    button(0,false); button(0,true);
    assert(sjoy.joybit[ACTION_MAGIC] && sjoy.button[ACTION_MAGIC]);
    button(0,false);
    puts("PASS: the button that closes the map does not cast magic");
    puts("PASS: raw edges, remapped gameplay actions, movement, reserved Options");

    choice(2,"dialog","Second");
    button(1,true);game_choice_logic();
    assert(game_choice.active && !ran);
    button(1,false);
    button(0,true);game_choice_logic();
    assert(!game_choice.active && result==1 && ran==1);
    button(0,false);
    choice(11,"start-2","Nevermind");
    strcpy(game_choice.line[1],"Slot 1 - 0:10 - Level 1");
    button(1,true);game_choice_logic();
    assert(!game_choice.active && result==11 && ran==1);
    button(1,false);
    choice(6,"escape","Quit");
    strcpy(game_choice.line[5],"Continue");
    button(1,true);game_choice_logic();
    assert(!game_choice.active && result==5);
    button(1,false);
    puts("PASS: fixed Cross selection and Circle cancellation in native choices");

    // Other campaigns keep their original script-defined assignments.
    campaign="/data/freedink/dmods/test";
    input_set_default_buttons();
    input_set_button_action(0,ACTION_MAGIC);
    input_set_button_action(1,ACTION_ATTACK);
    input_set_button_action(4,ACTION_BUTTON8);
    hd_controller_apply();
    assert(input_get_button_action(4)==ACTION_BUTTON8);
    choice(2,"dialog","Second");
    button(0,true);game_choice_logic();assert(game_choice.active);
    button(0,false);
    button(1,true);game_choice_logic();assert(!game_choice.active && result==1);
    button(1,false);
    campaign="/data/freedink/dink";
    hd_controller_apply();
    verify();
    puts("PASS: D-Mod assignment and choice semantics retained");

    // Reject invalid data (duplicates, range, version, short/long file).
    const char duplicate[]={'F','D','C','1',0,0,2,3,4};
    const char outofrange[]={'F','D','C','1',0,1,2,3,8};
    const char version[]={'F','D','C','2',0,1,2,3,4};
    const char extra[]={'F','D','C','1',0,1,2,3,4,0};
    for(const char *bad:{duplicate,outofrange,version}) {
        write_raw(path,bad,9);
        hd_controller_load(path);
        input_set_default_buttons();defaults();verify();
    }
    for(size_t n : {size_t(8),size_t(10)}) {
        write_raw(path,extra,n);
        hd_controller_load(path);
        input_set_default_buttons();defaults();verify();
    }
    assert(hd_controller_assign_row(4,3,path));
    assert(hd_controller_restore(path));
    hd_controller_load(path);defaults();verify();
    puts("PASS: invalid settings rejected and Restore Defaults persists");
    SDL_JoystickClose(jinfo);
    SDL_JoystickDetachVirtual(device);
    SDL_Quit();
}
