#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_pause.h"
#include "hd_resources.h"
#include "game_choice.h"
#include "dinkc.h"
#include "paths.h"

#include "hd_controller.h"
#include "hd_settings.h"
#include "input.h"
#include "cheats.h"
#include "game_state.h"
#include "SDL_mixer.h"
#include <cstdio>

extern void hd_title_click();
namespace {
int extra_selected=0; // 7: Audio Options, 8: Cheats
bool audio_open=false, cheats_open=false, settings_saved=true;
int audio_row=0, cheat_row=0, repeat_direction=0;
Uint32 repeat_at=0;
bool attempted=false;
hd::Font font={};
SDL_Surface *panel=nullptr,*frame=nullptr;

bool pause_context(SDL_Surface *target) {
    const auto &c=game_choice;
    return target && target->w==640 && target->h==480 &&
        paths_getdmoddir() && c.active && c.script>0 && c.script<MAX_SCRIPTS &&
        rinfo[c.script] && rinfo[c.script]->name &&
        !SDL_strcasecmp(rinfo[c.script]->name,"escape") &&
        !c.buffer[0] && c.newy==-5000 && c.last==6 &&
        c.cur_view==1 && c.cur_view_end==6 && c.cur>=1 && c.cur<=6;
}
bool pause_resources() {
    if(!attempted) {
        attempted=true;
        panel=hd::texture(FD_DATA_PATH("/hd/interface/large/pop_up.rttex"));
        if(panel && hd::font(FD_DATA_PATH("/hd/interface/font_normalx2.rtfont"),font))
            frame=SDL_CreateRGBSurfaceWithFormat(0,570,365,32,SDL_PIXELFORMAT_RGBA32);
    }
    return frame && panel && panel->w==570 && panel->h==365;
}
bool supported(SDL_Surface *target) {
    if(!pause_context(target)||!pause_resources()) return false;
    for(int i=1;i<=6;++i) {
        const char *label=!SDL_strcasecmp(game_choice.line[i],"Quit to Windows")?"Quit Game":game_choice.line[i];
        int width=font.text(label);
        if(width<=0||width>460) return false;
    }
    return true;
}
void consume_audio_edges() {
    for(int a=ACTION_FIRST;a<ACTION_LAST;++a)sjoy.button[a]=0;
    hd_cross_pressed=hd_circle_pressed=hd_options_pressed=hd_any_button_pressed=false;
    hd_physical_pressed=0;
    mouse1=0;
}
void click() { hd_title_click(); }
int step(int direction,Uint32 now,Uint32 interval) {
    if(!direction){repeat_direction=0;return 0;}
    if(direction!=repeat_direction){repeat_direction=direction;repeat_at=now+350;return direction;}
    if(SDL_TICKS_PASSED(now,repeat_at)){repeat_at=now+interval;return direction;}
    return 0;
}
void highlight(int y,int h) {
    SDL_Rect box={34,y,502,h};
    SDL_FillRect(frame,&box,SDL_MapRGBA(frame->format,91,55,28,255));
}
void ink(bool selected) {
    SDL_SetSurfaceColorMod(font.atlas,selected?255:40,selected?224:30,selected?155:12);
}
bool centered(const char *label,int y) {
    int w=font.text(label);return w>0&&w<=500&&font.text(label,frame,(570-w)/2,y)>=0;
}
bool slider(const char *label,int y,int volume,bool selected) {
    if(selected) highlight(y-8,72);
    ink(selected);
    char value[16];snprintf(value,sizeof value,"%d%%",(volume*100+64)/128);
    int w=font.text(value);
    if(w<=0||font.text(label,frame,55,y)<0||font.text(value,frame,515-w,y)<0)return false;
    SDL_Rect track={58,y+37,454,12};
    SDL_FillRect(frame,&track,SDL_MapRGB(frame->format,57,41,24));
    SDL_Rect fill={60,y+39,(450*volume)/MIX_MAX_VOLUME,8};
    if(fill.w)SDL_FillRect(frame,&fill,SDL_MapRGB(frame->format,231,183,85));
    return true;
}
}

void hd_pause_audio_reset() {
    extra_selected=0;audio_open=cheats_open=false;audio_row=cheat_row=0;repeat_direction=0;
    settings_saved=true;
}

// Native-only seventh and eighth choices. Never change DinkC's six choices/return values.
bool hd_pause_audio_input(SDL_Surface *target,Uint32 now) {
    if(!supported(target)){hd_pause_audio_reset();return false;}
    const bool back=hd_circle_pressed||hd_options_pressed||input_getscancodejustpressed(SDL_SCANCODE_ESCAPE);
    if(audio_open) {
        const int vertical=int(bool(sjoy.down))-int(bool(sjoy.up));
        const int horizontal=int(bool(sjoy.right))-int(bool(sjoy.left));
        if(back || (audio_row==2&&hd_cross_pressed)) {
            audio_open=false;repeat_direction=0;click();
        } else if(vertical) {
            int n=step(vertical*2,now,180);
            if(n){audio_row=(audio_row+(n>0?1:2))%3;click();}
        } else if(horizontal && audio_row<2) {
            int n=step(horizontal,now,120);
            if(n) {
                const int old=audio_row==0?Mix_VolumeMusic(-1):Mix_MasterVolume(-1);
                const int adjusted=SDL_clamp(old+n*16,0,MIX_MAX_VOLUME);
                if(old!=adjusted) {
                    if(audio_row==0) Mix_VolumeMusic(adjusted);
                    else Mix_MasterVolume(adjusted);
                    settings_saved=hd_audio_settings_save();click();
                }
            }
        } else repeat_direction=0;
        consume_audio_edges();return true;
    }
    if(cheats_open) {
        const int vertical=int(bool(sjoy.down))-int(bool(sjoy.up));
        if(back || (cheat_row==Cheats::rows&&hd_cross_pressed)) {
            cheats_open=false;repeat_direction=0;click();
        } else if(vertical) {
            const int n=step(vertical,now,180);
            if(n){cheat_row=(cheat_row+(n>0?1:Cheats::rows))%(Cheats::rows+1);click();}
        } else {
            repeat_direction=0;
            if(cheat_row<Cheats::rows && (hd_cross_pressed||sjoy.leftd||sjoy.rightd)) {
                cheats().change(cheat_row,sjoy.leftd?-1:1,*pgold);click();
            }
        }
        consume_audio_edges();return true;
    }
    if(extra_selected && back) {
        extra_selected=0;game_choice.cur=6;repeat_direction=0;
        click();consume_audio_edges();return true;
    }
    const int direction=int(bool(sjoy.down||sjoy.right))-int(bool(sjoy.up||sjoy.left));
    if(direction) {
        const int n=step(direction,now,180);
        if(n) {
            int row=extra_selected?extra_selected:game_choice.cur;
            row=(row-1+n+8)%8+1;
            extra_selected=row>6?row:0;
            if(!extra_selected)game_choice.cur=row;
            click();
        }
        consume_audio_edges();return true;
    }
    repeat_direction=0;
    if(extra_selected) {
        if(hd_cross_pressed) {
            if(extra_selected==7){audio_open=true;audio_row=0;settings_saved=true;}
            else {cheats_open=true;cheat_row=0;}
            click();
        }
        consume_audio_edges();return true;
    }
    return false;
}

bool hd_pause_render(SDL_Surface *target) {
    if(!supported(target))return false;
    SDL_FillRect(frame,nullptr,0);
    SDL_SetSurfaceBlendMode(panel,SDL_BLENDMODE_NONE);
    if(SDL_BlitSurface(panel,nullptr,frame,nullptr)<0)return false;
    if(audio_open) {
        ink(false);if(!centered("Audio Options",25))return false;
        if(!slider("Music Volume",83,Mix_VolumeMusic(-1),audio_row==0)||
           !slider("Sound Effects",165,Mix_MasterVolume(-1),audio_row==1))return false;
        if(audio_row==2)highlight(255,43);
        ink(audio_row==2);if(!centered("Back",261))return false;
        if(!settings_saved){ink(false);if(!centered("Settings not saved",312))return false;}
    } else if(cheats_open) {
        ink(false);if(!centered("Cheats",25))return false;
        for(int i=0;i<Cheats::rows;++i) {
            const int y=79+i*44;
            if(cheat_row==i)highlight(y-3,39);
            ink(cheat_row==i);
            const char *value=cheats().value(i);
            const int w=font.text(value);
            if(w<=0||font.text(Cheats::label(i),frame,55,y)<0||font.text(value,frame,515-w,y)<0)return false;
        }
        if(cheat_row==Cheats::rows)highlight(267,39);
        ink(cheat_row==Cheats::rows);if(!centered("Back",270))return false;
    } else {
        for(int i=1;i<=8;++i) {
            const char *label=i==8?"Cheats":i==7?"Audio Options":
                (!SDL_strcasecmp(game_choice.line[i],"Quit to Windows")?"Quit Game":game_choice.line[i]);
            bool selected=extra_selected?i==extra_selected:i==game_choice.cur;
            int y=24+(i-1)*39;
            if(selected)highlight(y-3,39);
            ink(selected);if(!centered(label,y))return false;
        }
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_BLEND);
    SDL_Rect dst={35,28,570,365};
    return SDL_BlitSurface(frame,nullptr,target,&dst)==0;
}

// Render the original title load choices without changing DinkC return values.
bool hd_load_render(SDL_Surface *target) {
    const auto &c=game_choice;
    if(!target || target->w!=640 || target->h!=480 ||
       !paths_getdmoddir() || SDL_strcmp(paths_getdmoddir(),FD_DATA_PATH("/dink")) ||
       !c.active || c.script<=0 || c.script>=MAX_SCRIPTS ||
       !rinfo[c.script] || !rinfo[c.script]->name ||
       SDL_strcasecmp(rinfo[c.script]->name,"start-2") ||
       c.last!=11 || c.cur_view<1 || c.cur_view_end>11 ||
       c.cur_view_end<c.cur_view || c.cur<c.cur_view || c.cur>c.cur_view_end ||
       c.buffer[0]) return false;
    static bool attempted=false;
    static hd::Font font={};
    static SDL_Surface *panel=nullptr,*frame=nullptr;
    if(!attempted) {
        attempted=true;
        panel=hd::texture(FD_DATA_PATH("/hd/interface/large/pop_up.rttex"));
        if(panel && hd::font(FD_DATA_PATH("/hd/interface/font_normal.rtfont"),font))
            frame=SDL_CreateRGBSurfaceWithFormat(0,570,365,32,SDL_PIXELFORMAT_RGBA32);
    }
    if(!frame || !panel || panel->w!=570 || panel->h!=365) return false;
    SDL_SetSurfaceBlendMode(panel,SDL_BLENDMODE_NONE);
    if(SDL_BlitSurface(panel,nullptr,frame,nullptr)<0) return false;
    SDL_SetSurfaceColorMod(font.atlas,40,30,12);
    int heading=font.text("Load Game");
    if(heading<=0 || font.text("Load Game",frame,(570-heading)/2,32)<0) return false;
    int count=c.cur_view_end-c.cur_view+1;
    int step=SDL_min(38,264/count);
    for(int i=c.cur_view;i<=c.cur_view_end;++i) {
        int y=62+(i-c.cur_view)*step;
        int width=font.text(c.line[i]);
        if(width<=0 || width>490) return false;
        if(i==c.cur) {
            SDL_Rect highlight={34,y-2,502,step};
            SDL_FillRect(frame,&highlight,SDL_MapRGBA(frame->format,91,55,28,255));
            SDL_SetSurfaceColorMod(font.atlas,255,224,155);
        } else SDL_SetSurfaceColorMod(font.atlas,40,30,12);
        if(font.text(c.line[i],frame,50,y)<0) return false;
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_BLEND);
    SDL_Rect dst={35,28,570,365};
    return SDL_BlitSurface(frame,nullptr,target,&dst)==0;
}
