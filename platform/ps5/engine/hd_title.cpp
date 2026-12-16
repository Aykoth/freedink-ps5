// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_title.h"
#include "hd_resources.h"
#include "game_engine.h"
#include "game_choice.h"
#include "live_sprites_manager.h"
#include "dinkc.h"
#include "input.h"
#include "paths.h"
#include "SDL_mixer.h"
#include "hd_settings.h"

void hd_title_click();
extern bool hd_circle_pressed;
extern bool hd_any_button_pressed;
int hd_latest_save();

namespace {
const char *scripts[]={"start-1","start-2","start-4"};
const char *files[]={"bkgd_stone","logo_dink","main_but_new","main_but_load","main_but_quit","main_but_continue","main_but_about","main_but_options"};
SDL_Surface *images[8]={};
SDL_Surface *frame=nullptr;
SDL_Surface *fire_frames[4]={};
int selected=0;
int continue_slot=0;
bool about_open=false, options_open=false;
int option_row=0;
bool settings_saved=true;
int volume_direction=0;
Uint32 volume_repeat_at=0;
hd::Font about_font={};
SDL_Surface *about_panel=nullptr;
SDL_Surface *back_arrow=nullptr;
SDL_Surface *glows[6]={};
float scales[6]={1.15f,1.f,1.f,1.f,1.f,1.f};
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
    for(int i=0;i<8;++i) {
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
        back_arrow=hd::texture("/data/freedink/hd/interface/large/button_arrow_back.rttex");
        about_panel=hd::texture("/data/freedink/hd/interface/large/pop_up.rttex");
        if(!hd::font("/data/freedink/hd/interface/font_normal.rtfont",about_font)) {
            SDL_FreeSurface(about_panel); about_panel=nullptr;
        }
    }
    if(ready) for(int i=0;i<6;++i) glows[i]=make_glow(images[i+2]);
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
void draw_back(bool active) {
    if(active) {
        SDL_Rect highlight={85,332,470,48};
        SDL_FillRect(frame,&highlight,SDL_MapRGB(frame->format,91,55,28));
    }
    if(back_arrow) {
        SDL_Rect arrow=SDL_Rect{273,335,42,42};
        SDL_BlitScaled(back_arrow,nullptr,frame,&arrow);
    }
    SDL_SetSurfaceColorMod(about_font.atlas,active?255:40,active?224:30,active?155:12);
    about_font.text("Back",frame,321,345);
    SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
}
bool draw(int i, SDL_Rect dst) {
    return SDL_BlitScaled(images[i],nullptr,frame,&dst)==0;
}
}
bool hd_title_input(int cursor) {
    int actions[3];
    if(cursor!=1 || !title_bindings(actions) || !prepare()) {entered=false;about_open=false;options_open=false;volume_direction=0;return false;}
    if(!entered) {selected=0;continue_slot=hd_latest_save();entered=true;}
    if(options_open) {
        if(sjoy.upd || sjoy.downd) {
            option_row=(option_row+(sjoy.downd?1:2))%3;
            volume_direction=0;
            hd_title_click();
        }
        int direction=option_row<2 ? int(bool(sjoy.right))-int(bool(sjoy.left)) : 0;
        Uint32 now=SDL_GetTicks();
        bool adjust=false;
        if(!direction) volume_direction=0;
        else if(direction!=volume_direction || sjoy.leftd || sjoy.rightd) {
            volume_direction=direction;
            volume_repeat_at=now+350;
            adjust=true;
        } else if(SDL_TICKS_PASSED(now,volume_repeat_at)) {
            volume_repeat_at=now+120;
            adjust=true;
        }
        if(adjust) {
            int volume=option_row==0?Mix_VolumeMusic(-1):Mix_MasterVolume(-1);
            int adjusted=SDL_clamp(volume+direction*16,0,MIX_MAX_VOLUME);
            if(adjusted!=volume) {
                if(option_row==0) Mix_VolumeMusic(adjusted);
                else Mix_MasterVolume(adjusted);
                settings_saved=hd_audio_settings_save();
                hd_title_click();
            }
        }
        if(hd_circle_pressed || sjoy.button[ACTION_MENU] ||
           (option_row==2 && sjoy.button[ACTION_ATTACK])) {
            options_open=false; volume_direction=0; hd_title_click();
        }
        sjoy.button[ACTION_MENU]=sjoy.button[ACTION_MAGIC]=sjoy.button[ACTION_ATTACK]=0;
        return true;
    }
    if(about_open) {
        bool pressed=hd_any_button_pressed || sjoy.upd || sjoy.downd || sjoy.leftd || sjoy.rightd;
        for(int a=ACTION_FIRST;a<ACTION_LAST;++a) pressed=pressed || sjoy.button[a];
        if(pressed) {
            for(int a=ACTION_FIRST;a<ACTION_LAST;++a) sjoy.button[a]=0;
            hd_circle_pressed=false; hd_any_button_pressed=false;
            sjoy.upd=sjoy.downd=sjoy.leftd=sjoy.rightd=0;
            about_open=false; hd_title_click();
        }
        return true;
    }
    int previous=selected;
    // Follow visual order, not the legacy script/action indices.
    static const int next[]={1,3,0,4,5,2};
    static const int previous_button[]={2,0,5,1,3,4};
    if(sjoy.leftd) { do {selected=previous_button[selected];} while((selected==3 && !continue_slot)||((selected==4 || selected==5) && !about_panel)); }
    if(sjoy.rightd) { do {selected=next[selected];} while((selected==3 && !continue_slot)||((selected==4 || selected==5) && !about_panel)); }
    if(sjoy.upd || sjoy.downd) {
        if(selected==0) selected=about_panel?4:2;
        else if(selected==1) selected=about_panel?5:2;
        else if(selected==3) selected=2;
        else if(selected==4) selected=0;
        else if(selected==5) selected=1;
        else selected=continue_slot?3:1;
    }
    if(previous!=selected) hd_title_click();
    if(sjoy.button[ACTION_ATTACK]) {
        hd_title_click();
        sjoy.button[ACTION_ATTACK]=0;
        if(selected==5) {options_open=about_panel!=nullptr;option_row=0;volume_direction=0;} else if(selected==4) {about_open=about_panel!=nullptr;} else if(selected==3) {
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
    SDL_Rect buttons[]={{64,300,160,50},{240,300,160,50},{456,390,81,40},{416,300,160,50},{64,385,139,50},{240,385,160,50}};
    Uint32 now=SDL_GetTicks();
    float delta=last_frame?SDL_min(now-last_frame,120u)/120.f:1.f;
    last_frame=now;
    for(int i=0;i<6;++i) {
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
        Uint8 shade=((i==3 && !continue_slot)||((i==4 || i==5) && !about_panel))?90:((i==selected || loading)?255:178);
        SDL_SetSurfaceColorMod(images[i+2],shade,shade,shade);
        bool ok=draw(i+2,r);
        SDL_SetSurfaceColorMod(images[i+2],255,255,255);
        if(!ok) return false;
    }
    if(about_open && about_panel) {
        SDL_Rect panel={35,58,570,365};
        SDL_BlitSurface(about_panel,nullptr,frame,&panel);
        const char *lines[]={"About GNU FreeDink","Dink Smallwood - Seth A. Robinson / RTsoft",
            "GNU FreeDink - Sylvain Beucler and contributors",
            "Native PS5 port - Aykoth","RC3 development build","GNU GPL v3 or later (engine)",
            "Game assets supplied by the player","github.com/Aykoth/freedink-ps5"};
        SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
        for(int i=0;i<8;++i) {
            int w=about_font.text(lines[i]);
            if(w>0 && w<510) about_font.text(lines[i],frame,(640-w)/2,92+i*32);
        }
        const char *hint="Press any button to close";
        int w=about_font.text(hint);
        about_font.text(hint,frame,(640-w)/2,355);

    }
    if(options_open && about_panel) {
        SDL_Rect panel={35,58,570,365};
        SDL_BlitSurface(about_panel,nullptr,frame,&panel);
        SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
        int w=about_font.text("Options");
        about_font.text("Options",frame,(640-w)/2,92);
        for(int i=0;i<2;++i) {
            int y=131+i*56;
            if(option_row==i) {
                SDL_Rect highlight={85,y,470,48};
                SDL_FillRect(frame,&highlight,SDL_MapRGB(frame->format,91,55,28));
            }
            SDL_SetSurfaceColorMod(about_font.atlas,option_row==i?255:40,option_row==i?224:30,option_row==i?155:12);
            char label[80];
            SDL_snprintf(label,sizeof(label),"%s     < %d%% >",i==0?"Music volume":"Sound effects",
                (i==0?Mix_VolumeMusic(-1):Mix_MasterVolume(-1))*100/MIX_MAX_VOLUME);
            w=about_font.text(label);
            about_font.text(label,frame,(640-w)/2,y+14);
        }
        SDL_SetSurfaceColorMod(about_font.atlas,40,30,12);
        w=about_font.text("Left / Right to adjust");
        about_font.text("Left / Right to adjust",frame,(640-w)/2,255);
        const char *status=settings_saved?"Settings saved automatically":"Could not save settings";
        w=about_font.text(status);
        about_font.text(status,frame,(640-w)/2,285);
        draw_back(option_row==2);
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_NONE);
    return SDL_BlitSurface(frame,nullptr,target,nullptr)==0;
}
