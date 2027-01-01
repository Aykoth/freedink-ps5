#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_pause.h"
#include "hd_resources.h"
#include "hd_art.h"
#include "game_choice.h"
#include "dinkc.h"
#include "paths.h"

#include "hd_controller.h"
#include "hd_settings.h"
#include "input.h"
#include "cheats.h"
#include "quick_save.h"
#include "problem_report.h"
#include "quest_keys.h"
#include "live_sprites_manager.h"
#include "game_state.h"
#include "SDL_mixer.h"
#include <cstdio>
#include <string>
#include <vector>

extern void hd_title_click();
namespace {
// Rows of the pause menu: 1 to 99 are the script's own choices, the rest are ours.
enum { AUDIO=101, CHEATS, QUICK_SAVE, QUICK_LOAD, BUTTONS, REPORT, MORE, BACK };
int extra_selected=0;      // one of ours, or 0 while game_choice.cur says which of the script's
bool more_open=false;      // our rows on a page of their own
std::string opening;       // the list the script opened with; the ones that follow keep the original box
bool own_script=false;     // the add-on has a pause script of its own
bool audio_open=false, cheats_open=false, keys_open=false, report_open=false, settings_saved=true;
std::string report_name;   // empty: it could not be written
int audio_row=0, cheat_row=0, key_row=0, repeat_direction=0;
Uint32 repeat_at=0;
bool attempted=false;
hd::Font font={};
SDL_Surface *panel=nullptr,*frame=nullptr;

bool pause_script() {
    const auto &c=game_choice;
    return c.active && c.script>0 && c.script<MAX_SCRIPTS && rinfo[c.script] && rinfo[c.script]->name &&
        !SDL_strcasecmp(rinfo[c.script]->name,"escape");
}
std::string list_text() {
    std::string all;
    if(pause_script()) for(int i=1;i<=game_choice.last;++i) (all+=game_choice.line[i])+='\n';
    return all;
}
bool pause_context(SDL_Surface *target) {
    const auto &c=game_choice;
    return target && target->w==640 && target->h==480 && paths_getdmoddir() && pause_script() &&
        c.last>=2 && c.last<=11 && c.cur>=1 && c.cur<=c.last && list_text()==opening;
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
// The script's words above its choices, in lines that fit; without the colour codes.
std::vector<std::string> heading() {
    std::vector<std::string> lines;
    std::string line,word;
    const auto flush=[&]{
        if(word.empty()) return;
        const std::string both=line.empty()?word:line+" "+word;
        if(!line.empty() && font.text(both.c_str())>490) {lines.push_back(line);line=word;} else line=both;
        word.clear();
    };
    for(const char *p=game_choice.buffer;;++p) {
        if(*p=='`' && p[1]) {++p;continue;}
        if(*p && !SDL_isspace(static_cast<unsigned char>(*p))) {word+=*p;continue;}
        flush();
        if(!*p || *p=='\n') {if(!line.empty()) lines.push_back(line);line.clear();}
        if(!*p) break;
    }
    return lines;
}
bool supported(SDL_Surface *target) { return pause_context(target) && pause_resources() && heading().size()<=3; }
bool says(int i,const char *words) { return i<=game_choice.last && !SDL_strcasecmp(game_choice.line[i],words); }
// The campaign's six choices, which many add-ons have too.
bool usual() {
    return game_choice.last==6 && says(1,"Load a previously saved game") && says(5,"Continue") &&
        says(6,"View/change gamepad buttons");
}
// The script's own way back to the game, or 0.
int resume_choice() {
    static const char *const words[]={"Continue","Resume","Back to game","Back to the game","Return to game","Return to the game"};
    for(const char *w:words) for(int i=1;i<=game_choice.last;++i)
        if(!SDL_strncasecmp(game_choice.line[i],w,SDL_strlen(w))) return i;
    return 0;
}
bool quick_file=false;
// Not shown: the campaign's Help (keyboard keys), unless the add-on wrote its own, and the original button list (Gamepad
// options in the main menu does that). DinkC's numbers stay as they are.
bool row_hidden(int row) {
    if(row==QUICK_LOAD) return !quick_file;
    if(row==BUTTONS) return quest_keys().empty();
    if(row>=AUDIO) return false;
    return says(row,"View/change gamepad buttons") || (row==4 && usual() && !own_script && says(4,"Help"));
}
// From top to bottom.
std::vector<int> rows() {
    std::vector<int> all,ours={QUICK_SAVE,QUICK_LOAD,BUTTONS,AUDIO,CHEATS,REPORT},r;
    if(more_open) {all=ours;all.push_back(BACK);}
    else if(usual()) all={1,QUICK_SAVE,QUICK_LOAD,2,3,4,5,6,BUTTONS,AUDIO,CHEATS,REPORT};
    else {
        for(int i=1;i<=game_choice.last;++i) all.push_back(i);
        int count=0;
        for(int i:all) count+=!row_hidden(i);
        for(int i:ours) count+=!row_hidden(i);
        if(count+int(heading().size())<=9) all.insert(all.end(),ours.begin(),ours.end()); else all.push_back(MORE);
    }
    for(int i:all) if(!row_hidden(i)) r.push_back(i);
    return r;
}
// Back to the game the way the script does it; without such a choice the script just ends.
void leave_menu() {
    const int script=game_choice.script,row=resume_choice();
    game_choice_stop();
    if(row) {*presult=game_choice.line_return[row];run_script(script);}
    else {kill_script(script);spr[1].freeze=0;}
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
    hd_menu_fill(frame,&box,SDL_MapRGBA(frame->format,91,55,28,255));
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
    hd_menu_fill(frame,&track,SDL_MapRGB(frame->format,57,41,24));
    SDL_Rect fill={60,y+39,(450*volume)/MIX_MAX_VOLUME,8};
    if(fill.w)hd_menu_fill(frame,&fill,SDL_MapRGB(frame->format,231,183,85));
    return true;
}
}

void hd_pause_audio_reset() {
    extra_selected=0;audio_open=cheats_open=keys_open=report_open=false;audio_row=cheat_row=key_row=0;repeat_direction=0;
    settings_saved=true;quick_file=quick_exists();more_open=false;
}
// The pause script has just shown its first list.
void hd_pause_opened() {
    hd_pause_audio_reset();
    opening=list_text();
    own_script=false;
    if(!hd_base_campaign()) for(const char *name:{"story/escape.d","story/escape.c"})
        if(FILE *f=paths_dmodfile_fopen(name,"rb")) {own_script=true;fclose(f);}
}

// Our own rows beside the script's. Never change DinkC's choices or return values.
bool hd_pause_audio_input(SDL_Surface *target,Uint32 now) {
    // game_choice.cpp knows the campaign's list; here for all others.
    if(hd_circle_pressed && pause_script() && list_text()==opening && (!usual() || game_choice.buffer[0]) && !extra_selected && !more_open &&
       !audio_open && !cheats_open && !keys_open && !report_open && resume_choice()) {
        hd_circle_used=true;consume_audio_edges();click();leave_menu();return true;
    }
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
    if(keys_open) {
        const int count=int(quest_keys().size());
        const int vertical=int(bool(sjoy.down))-int(bool(sjoy.up));
        if(back || (key_row==count&&hd_cross_pressed)) {
            keys_open=false;repeat_direction=0;click();
        } else if(vertical) {
            const int n=step(vertical,now,180);
            if(n){key_row=(key_row+(n>0?1:count))%(count+1);click();}
        } else {
            repeat_direction=0;
            if(key_row<count && hd_cross_pressed) {
                // Use the key now: leave the menu, then its script runs.
                const int code=quest_keys()[key_row].code;
                consume_audio_edges();
                leave_menu();quest_key_soon(code);
                return true;
            }
            if(key_row<count && (sjoy.leftd||sjoy.rightd)) {settings_saved=quest_key_turn(key_row,sjoy.leftd?-1:1);click();}
        }
        consume_audio_edges();return true;
    }
    if(report_open) {
        if(back || hd_cross_pressed) {report_open=false;repeat_direction=0;click();}
        consume_audio_edges();return true;
    }
    const std::vector<int> list=rows();
    if(more_open && back) {
        more_open=false;extra_selected=MORE;repeat_direction=0;
        click();consume_audio_edges();return true;
    }
    if(extra_selected && back) {
        extra_selected=0;repeat_direction=0;
        for(int i:list) if(i<AUDIO) game_choice.cur=i;
        click();consume_audio_edges();return true;
    }
    const int direction=int(bool(sjoy.down||sjoy.right))-int(bool(sjoy.up||sjoy.left));
    if(direction) {
        const int n=step(direction,now,180);
        if(n) {
            const int here=extra_selected?extra_selected:game_choice.cur,count=int(list.size());
            int at=0;
            while(at<count-1 && list[at]!=here) ++at;
            const int row=list[(at+n+count)%count];
            extra_selected=row>=AUDIO?row:0;
            if(!extra_selected)game_choice.cur=row;
            click();
        }
        consume_audio_edges();return true;
    }
    repeat_direction=0;
    if(extra_selected) {
        if(hd_cross_pressed) {
            const int row=extra_selected;
            if(row==QUICK_SAVE || row==QUICK_LOAD) {
                extra_selected=0;consume_audio_edges();
                if(row==QUICK_SAVE) {leave_menu();quick_save_soon();}
                else quick_load_from_menu();
                return true;
            }
            if(row==AUDIO){audio_open=true;audio_row=0;settings_saved=true;}
            else if(row==BUTTONS){keys_open=true;key_row=0;settings_saved=true;}
            else if(row==CHEATS){cheats_open=true;cheat_row=0;}
            else if(row==REPORT){report_name=problem_report_write();report_open=true;}
            else if(row==MORE){more_open=true;extra_selected=QUICK_SAVE;}
            else {more_open=false;extra_selected=MORE;}
            click();
        }
        consume_audio_edges();return true;
    }
    return false;
}

bool hd_pause_render(SDL_Surface *target) {
    if(!supported(target))return false;
    SDL_FillRect(frame,nullptr,0);
    hd_menu_begin(frame,35,28);
    SDL_SetSurfaceBlendMode(panel,SDL_BLENDMODE_NONE);
    if(hd_menu_blit(panel,nullptr,frame,nullptr)<0)return false;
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
    } else if(keys_open) {
        const auto &keys=quest_keys();
        const int count=int(keys.size()), shown=5, first=SDL_clamp(key_row-shown/2,0,SDL_max(0,count-shown));
        ink(false);if(!centered("Add-on Buttons",25))return false;
        for(int i=first;i<count && i<first+shown;++i) {
            const int y=66+(i-first)*36;
            if(key_row==i)highlight(y-2,35);
            ink(key_row==i);
            char value[24];snprintf(value,sizeof value,"< %s >",quest_button_name(keys[i].button));
            const std::string name=quest_key_name(keys[i].code);
            const int w=font.text(value);
            if(w<=0||font.text(name.c_str(),frame,55,y)<0||font.text(value,frame,515-w,y)<0)return false;
        }
        if(key_row==count)highlight(249,36);
        ink(key_row==count);if(!centered("Back",251))return false;
        ink(false);
        if(!settings_saved){if(!centered("Settings not saved",300))return false;}
        else if(key_row<count && !centered("Left / Right: button   Cross: use now",300))return false;
    } else if(report_open) {
        ink(false);if(!centered("Report a Problem",25))return false;
        const bool ok=!report_name.empty();
        const std::string words[]={ok?"The last minute was saved as":"The report could not be saved.",ok?report_name:"Is the drive full?",
            ok?"in the folder freedink/reports":"",ok?"Please attach it in our GitHub Issues:":"",ok?"Aykoth / freedink-ps5":""};
        int y=76;
        for(const auto &w:words) {if(!w.empty()&&!centered(w.c_str(),y))return false;y+=36;}
        highlight(267,39);
        ink(true);if(!centered("Back",270))return false;
    } else {
        const std::vector<int> list=rows();
        const std::vector<std::string> title=heading();
        const int count=int(list.size()+title.size()),step=count>8?SDL_min(35,336/count):39;
        int y=(365-count*step)/2+3;
        ink(false);
        for(const auto &words:title) {if(!centered(words.c_str(),y))return false;y+=step;}
        for(int i:list) {
            static const char *const names[]={"Audio Options","Cheats","Quick Save","Quick Load","Add-on Buttons","Report a Problem","More Options","Back"};
            std::string label=i>=AUDIO?names[i-AUDIO]:says(i,"Quit to Windows")||says(i,"Quit to OS")?"Quit Game":game_choice.line[i];
            for(size_t p;(p=label.find('`'))!=std::string::npos;) label.erase(p,2);
            if(font.text(label.c_str())>460 || font.text(label.c_str())<=0) {
                while(label.size()>1 && font.text((label+"...").c_str())>460) label.pop_back();
                label+="...";
            }
            const bool selected=i==(extra_selected?extra_selected:game_choice.cur);
            if(selected)highlight(y-3,step);
            ink(selected);if(!centered(label.c_str(),y))return false;
            y+=step;
        }
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_BLEND);
    SDL_Rect dst={35,28,570,365};
    return SDL_BlitSurface(frame,nullptr,target,&dst)==0;
}

// Render the title screen's load choices without changing DinkC return values. The pause menu's load list keeps the
// original box, the same as when saving (user decision, 2026-12-27).
bool hd_load_render(SDL_Surface *target) {
    const auto &c=game_choice;
    if(!target || target->w!=640 || target->h!=480 ||
       !paths_getdmoddir() ||
       !c.active || c.script<=0 || c.script>=MAX_SCRIPTS ||
       !rinfo[c.script] || !rinfo[c.script]->name ||
       c.last!=11 || SDL_strcasecmp(rinfo[c.script]->name,"start-2") ||
       SDL_strcmp(paths_getdmoddir(),FD_DATA_PATH("/dink")) || c.cur_view<1 || c.cur_view_end>11 ||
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
        static hd::Font twice={};
        if(frame && hd::font(FD_DATA_PATH("/hd/interface/font_normalx2.rtfont"),twice)) hd_menu_font(font,twice);
    }
    if(!frame || !panel || panel->w!=570 || panel->h!=365) return false;
    hd_menu_begin(frame,35,28);
    SDL_SetSurfaceBlendMode(panel,SDL_BLENDMODE_NONE);
    if(hd_menu_blit(panel,nullptr,frame,nullptr)<0) return false;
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
            hd_menu_fill(frame,&highlight,SDL_MapRGBA(frame->format,91,55,28,255));
            SDL_SetSurfaceColorMod(font.atlas,255,224,155);
        } else SDL_SetSurfaceColorMod(font.atlas,40,30,12);
        if(font.text(c.line[i],frame,50,y)<0) return false;
    }
    SDL_SetSurfaceBlendMode(frame,SDL_BLENDMODE_BLEND);
    SDL_Rect dst={35,28,570,365};
    return SDL_BlitSurface(frame,nullptr,target,&dst)==0;
}
