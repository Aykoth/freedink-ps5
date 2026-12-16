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
int hd_latest_save();

namespace {
const char *scripts[]={"start-1","start-2","start-4"};
const char *files[]={"bkgd_stone","logo_dink","main_but_new","main_but_load","main_but_quit","main_but_continue"};
SDL_Surface *images[6]={};
SDL_Surface *frame=nullptr;
SDL_Surface *fire_frames[4]={};
int selected=0;
int continue_slot=0;
SDL_Surface *glows[4]={};
float scales[4]={1.15f,1.f,1.f,1.f};
Uint32 last_frame=0;

// Cache a soft alpha-mask halo, rather than a rectangular highlight.
SDL_Surface *make_glow(SDL_Surface *src) {
    SDL_Surface *out=SDL_CreateRGBSurfaceWithFormat(0,src->w+12,src->h+12,32,SDL_PIXELFORMAT_RGBA32);
    if(!out) return nullptr;
    if(SDL_LockSurface(src)<0) { SDL_FreeSurface(out); return nullptr; }
    if(SDL_LockSurface(out)<0) { SDL_UnlockSurface(src); SDL_FreeSurface(out); return nullptr; }
    for(int y=0;y<out->h;++y) for(int x=0;x<out->w;++x) {
        unsigned sum=0;
        for(int dy=-5;dy<=5;++dy) for(int dx=-5;dx<=5;++dx) {
            int sx=x-6+dx,sy=y-6+dy;
            if(sx>=0 && sy>=0 && sx<src->w && sy<src->h)
                sum+=static_cast<Uint8*>(src->pixels)[sy*src->pitch+sx*4+3];
        }
        Uint8 *d=static_cast<Uint8*>(out->pixels)+y*out->pitch+x*4;
        d[0]=255; d[1]=177; d[2]=45; d[3]=sum/121;
    }
    SDL_UnlockSurface(out); SDL_UnlockSurface(src);
    SDL_SetSurfaceBlendMode(out,SDL_BLENDMODE_BLEND);
    return out;
}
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
    for(int i=0;i<6;++i) {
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
    if(ready) for(int i=0;i<4;++i) glows[i]=make_glow(images[i+2]);
    if(ready) {
        SDL_Surface *fire=hd::texture("/data/freedink/hd/interface/ipad/bkgd_anim_fire.rttex",true);
        if(fire && fire->w==1024 && fire->h==1024) {
            SDL_SetSurfaceBlendMode(fire,SDL_BLENDMODE_NONE);
            for(int i=0;i<4;++i) {
                fire_frames[i]=SDL_CreateRGBSurfaceWithFormat(0,1024,256,32,SDL_PIXELFORMAT_RGBA32);
                SDL_Rect src={0,i*256,1024,256};
                if(!fire_frames[i] || SDL_BlitSurface(fire,&src,fire_frames[i],nullptr)<0) {
                    for(auto &f:fire_frames) {SDL_FreeSurface(f);f=nullptr;}
                    break;
                }
                SDL_SetSurfaceBlendMode(fire_frames[i],SDL_BLENDMODE_BLEND);
            }
        }
        SDL_FreeSurface(fire);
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
    if(!entered) {selected=0;continue_slot=hd_latest_save();entered=true;}
    int previous=selected;
    if(sjoy.leftd || sjoy.upd) selected=(selected+3)%4;
    if(sjoy.rightd || sjoy.downd) selected=(selected+1)%4;
    if(previous!=selected) hd_title_click();
    if(sjoy.button[ACTION_ATTACK]) {
        hd_title_click();
        sjoy.button[ACTION_ATTACK]=0;
        if(selected==3) {
            continue_slot=hd_latest_save();
            if(continue_slot && locate(actions[1],"CLICK")) {
                run_script(actions[1]);
                if(game_choice.active && game_choice.last==11 &&
                   game_choice.script>0 && game_choice.script<MAX_SCRIPTS &&
                   rinfo[game_choice.script] && rinfo[game_choice.script]->name &&
                   !SDL_strcasecmp(rinfo[game_choice.script]->name,"start-2") &&
                   game_choice.line_return[continue_slot]==continue_slot) {
                    int script=game_choice.script;
                    game_choice_stop();
                    *presult=continue_slot;
                    run_script(script);
                }
            }
        } else if(locate(actions[selected],"CLICK")) run_script(actions[selected]);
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
    SDL_Surface *fire=fire_frames[(SDL_GetTicks()/125)%4];
    if(fire) {
        SDL_Rect dst={0,320,640,160};
        SDL_BlitScaled(fire,nullptr,frame,&dst);
    }
    if(!draw(1,{64,30,512,256})) return false;
    SDL_Rect buttons[]={{64,300,160,50},{240,300,160,50},{280,410,81,40},{416,300,160,50}};
    Uint32 now=SDL_GetTicks();
    float delta=last_frame?SDL_min(now-last_frame,120u)/120.f:1.f;
    last_frame=now;
    for(int i=0;i<4;++i) {
        SDL_Rect r=buttons[i];
        float goal=(!loading && i==selected)?1.15f:1.f;
        float change=0.15f*delta;
        scales[i]=scales[i]<goal?SDL_min(goal,scales[i]+change):SDL_max(goal,scales[i]-change);
        int w=int(r.w*scales[i]+0.5f),h=int(r.h*scales[i]+0.5f);
        r.x-=(w-r.w)/2; r.y-=(h-r.h)/2; r.w=w; r.h=h;
        if(!loading && i==selected && glows[i]) {
            int px=SDL_max(1,6*w/images[i+2]->w),py=SDL_max(1,6*h/images[i+2]->h);
            SDL_Rect halo={r.x-px,r.y-py,r.w+2*px,r.h+2*py};
            SDL_BlitScaled(glows[i],nullptr,frame,&halo);
        }
        Uint8 shade=(i==3 && !continue_slot)?90:((i==selected || loading)?255:178);
        SDL_SetSurfaceColorMod(images[i+2],shade,shade,shade);
        bool ok=draw(i+2,r);
        SDL_SetSurfaceColorMod(images[i+2],255,255,255);
        if(!ok) return false;
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_NONE);
    return SDL_BlitSurface(frame,nullptr,target,nullptr)==0;
}
