// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_title.h"
#include "hd_resources.h"
#include "game_engine.h"
#include "game_choice.h"
#include "live_sprites_manager.h"
#include "dinkc.h"
#include "input.h"
#include "paths.h"

void hd_title_click();

namespace {
const char *scripts[]={"start-1","start-2","start-4"};
const char *files[]={"bkgd_stone","logo_dink","main_but_new","main_but_load","main_but_quit"};
SDL_Surface *images[5]={};
SDL_Surface *frame=nullptr;
SDL_Surface *fire=nullptr;
int selected=0;
bool ready=false, attempted=false, entered=false;

bool title_bindings(int *out) {
    if (!paths_getdmoddir() || SDL_strcmp(paths_getdmoddir(), "/data/freedink/dink") || mode!=1 || game_choice.active || !spr[1].active || spr[1].brain!=13) return false;
    for(int i=0;i<3;++i) out[i]=0;
    for(int h=2;h<=last_sprite_created;++h) {
        if (!spr[h].active || spr[h].touch_damage!=-1) continue;
        int s=spr[h].script;
        if(s<=0 || s>=MAX_SCRIPTS || !rinfo[s] || !rinfo[s]->name) return false;
        int i=0;
        for(;i<3;++i) if(!SDL_strcasecmp(rinfo[s]->name,scripts[i])) break;
        if(i==3 || out[i]) return false;
        out[i]=s;
    }
    return out[0] && out[1] && out[2];
}
bool prepare() {
    if(attempted) return ready;
    attempted=true;
    for(int i=0;i<5;++i) {
        char path[160];
        SDL_snprintf(path,sizeof(path),"/data/freedink/hd/interface/ipad/%s.rttex",files[i]);
        images[i]=hd::texture(path);
        if(!images[i]) {
            for(auto &image:images) { SDL_FreeSurface(image); image=nullptr; }
            return false;
        }
    }
    frame=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_RGBA32);
    ready=frame!=nullptr;
    if(ready) {
        fire=hd::texture("/data/freedink/hd/interface/ipad/bkgd_anim_fire.rttex");
        if(fire && (fire->w!=1024 || fire->h!=1024)) {
            SDL_FreeSurface(fire); fire=nullptr;
        }
    }
    return ready;
}
bool draw(int i, SDL_Rect dst) {
    return SDL_BlitScaled(images[i],nullptr,frame,&dst)==0;
}
}
bool hd_title_input(int cursor) {
    int actions[3];
    if(cursor!=1 || !title_bindings(actions) || !prepare()) {entered=false;return false;}
    if(!entered) {selected=0;entered=true;}
    int previous=selected;
    if(sjoy.leftd || sjoy.upd) selected=(selected+2)%3;
    if(sjoy.rightd || sjoy.downd) selected=(selected+1)%3;
    if(previous!=selected) hd_title_click();
    if(sjoy.button[ACTION_ATTACK]) {
        hd_title_click();
        sjoy.button[ACTION_ATTACK]=0;
        if(locate(actions[selected],"CLICK")) run_script(actions[selected]);
    }
    return true;
}
bool hd_title_render(SDL_Surface *target) {
    int actions[3];
    const auto &c=game_choice;
    bool loading=mode==1 && paths_getdmoddir() && !SDL_strcmp(paths_getdmoddir(),"/data/freedink/dink") &&
        c.active && c.script>0 && c.script<MAX_SCRIPTS && rinfo[c.script] && rinfo[c.script]->name &&
        !SDL_strcasecmp(rinfo[c.script]->name,"start-2") && c.last==11;
    if(!target || target->w!=640 || target->h!=480 || (!loading && !title_bindings(actions)) || !prepare()) return false;
    if(!draw(0,{0,0,640,480})) return false;
    // Original HD sheet: four vertical frames, 125 ms per frame.
    if(fire) {
        SDL_Rect src={0,int((SDL_GetTicks()/125)%4)*256,1024,256};
        SDL_Rect dst={0,320,640,160};
        SDL_BlitScaled(fire,&src,frame,&dst);
    }
    if(!draw(1,{64,30,512,256})) return false;
    SDL_Rect buttons[]={{64,320,160,50},{240,320,160,50},{456,326,81,40}};
    for(int i=0;i<3;++i) {
        SDL_Rect r=buttons[i];
        Uint8 shade=(i==selected || loading)?255:185;
        SDL_SetSurfaceColorMod(images[i+2],shade,shade,shade);
        bool ok=draw(i+2,r);
        SDL_SetSurfaceColorMod(images[i+2],255,255,255);
        if(!ok) return false;
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_NONE);
    return SDL_BlitSurface(frame,nullptr,target,nullptr)==0;
}
