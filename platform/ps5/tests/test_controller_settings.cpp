// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise the actual PS5 input polling, choice handling and profile code
// on an SDL virtual joystick, without game data or a console.
#include "SDL.h"
#include "input.h"
#include "game_engine.h"
#include "game_choice.h"
#include "gfx_fonts.h"
#include "dinkc.h"
#include "hd_controller.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>

extern void check_joystick();
struct wait_for_button wait4b{};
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

    // Every action and direction swaps exactly the two affected rows.
    for(int row=0;row<5;++row) for(int direction : {-1,1}) {
        assert(hd_controller_restore(path));
        for(int step=0;step<5;++step) {
            int before[5];
            for(int i=0;i<5;++i) before[i]=hd_controller_button(i);
            int target=(before[row]+direction+5)%5;
            assert(hd_controller_change(row,direction,path));
            for(int i=0;i<5;++i)
                assert(hd_controller_button(i)==(i==row?target:(before[i]==target?before[row]:before[i])));
            verify();
        }
        assert(hd_controller_button(row)==row);
    }
    assert(!hd_controller_change(5,1,path));
    assert(!hd_controller_change(0,0,path));
    assert(hd_controller_restore(path));
    assert(hd_controller_change(0,1,path));
    assert(hd_controller_button(0)==1 && hd_controller_button(1)==0);
    std::string missing=std::string(path)+"/missing";
    assert(!hd_controller_change(0,1,missing.c_str()));
    assert(hd_controller_button(0)==1);
    // The legacy pause-menu mapper uses the same exact assignment operation.
    assert(!hd_controller_assign(6,ACTION_ATTACK,path));
    assert(!hd_controller_assign(0,ACTION_MENU,path));
    assert(hd_controller_assign(4,ACTION_ATTACK,path));
    assert(hd_controller_button(0)==4 && hd_controller_button(4)==1);
    verify();
    assert(hd_controller_restore(path));
    assert(hd_controller_change(0,1,path));
    puts("PASS: swaps, wrapping, legacy mapper, reserved controls, failed-write rollback");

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
    puts("PASS: raw edges, remapped gameplay actions, movement, reserved Options");

    choice(2,"dialog","Second");
    button(1,true);game_choice_logic();
    assert(game_choice.active && !ran);
    button(1,false);
    button(0,true);game_choice_logic();
    assert(!game_choice.active && result==1 && ran==1);
    button(0,false);
    choice(11,"start-2","Nevermind");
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
    assert(hd_controller_change(4,-1,path));
    assert(hd_controller_restore(path));
    hd_controller_load(path);defaults();verify();
    puts("PASS: invalid settings rejected and Restore Defaults persists");
    SDL_JoystickClose(jinfo);
    SDL_JoystickDetachVirtual(device);
    SDL_Quit();
}
