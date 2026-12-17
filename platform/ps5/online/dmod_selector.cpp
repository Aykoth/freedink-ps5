#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_store.h"
#include "../engine/hd_resources.h"
#include "SDL.h"
#include "SDL_ttf.h"
#include "gfx.h"
#include "game_engine.h"
#include "../engine/hd_controller.h"
#include "IOGfxDisplay.h"
#include "IOGfxSurfaceSW.h"
#include "input.h"
#include "paths.h"
#include "log.h"
#include <algorithm>
#include <string>
#include <vector>
extern "C" void fd_checkpoint(const char *);
extern void check_joystick();
extern bool paths_select_managed_dmod(const std::string &id);

namespace {
struct Menu {
    SDL_Surface *frame=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *panel=hd::texture(FD_DATA_PATH("/hd/interface/large/pop_up.rttex"));
    hd::Font font={};
    TTF_Font *fallback=nullptr;
    Menu() {
        if(!hd::font(FD_DATA_PATH("/hd/interface/font_normal.rtfont"),font))
            fallback=TTF_OpenFont(FD_DATA_PATH("/LiberationSans-Regular.ttf"),22);
    }
    ~Menu() {
        SDL_FreeSurface(frame);SDL_FreeSurface(panel);SDL_FreeSurface(font.atlas);
        if(fallback)TTF_CloseFont(fallback);
    }
    bool ready() const {return frame&&(font.atlas||fallback);}
    void fill(SDL_Rect r,Uint8 a,Uint8 b,Uint8 c) {
        SDL_FillRect(frame,&r,SDL_MapRGB(frame->format,a,b,c));
    }
    void background() {
        fill({0,0,640,480},30,25,21);
        if(panel) {
            SDL_Rect p={28,38,584,404};
            SDL_BlitScaled(panel,nullptr,frame,&p);
        } else fill({30,44,580,392},208,183,138);
    }
    int width(const std::string&s) {
        if(font.atlas)return font.text(s.c_str());
        int w=0,h=0;TTF_SizeUTF8(fallback,s.c_str(),&w,&h);return w;
    }
    void text(std::string s,int x,int y,int maxw=480,bool highlight=false) {
        // ASCII labels from the validated manifest. Clip by measured width.
        if(width(s)>maxw) {
            while(!s.empty()&&width(s+"...")>maxw)s.pop_back();
            s+="...";
        }
        if(x<0)x=(640-width(s))/2;
        Uint8 r=highlight?255:47,g=highlight?229:30,b=highlight?167:17;
        if(font.atlas) {
            SDL_SetSurfaceColorMod(font.atlas,r,g,b);
            font.text(s.c_str(),frame,x,y);
        } else {
            SDL_Color col={r,g,b,255};
            SDL_Surface *t=TTF_RenderUTF8_Blended(fallback,s.c_str(),col);
            if(t){SDL_Rect dst={x,y,0,0};SDL_BlitSurface(t,nullptr,frame,&dst);SDL_FreeSurface(t);}
        }
    }
    void row(std::string s,int y,bool active) {
        if(active)fill({94,y,452,33},92,54,28);
        text(s,108,y+5,420,active);
    }
    void present() {
        auto *back=static_cast<IOGfxSurfaceSW*>(IOGFX_backbuffer);
        SDL_BlitSurface(frame,nullptr,back->image,nullptr);
        g_display->clear();g_display->flipStretch(IOGFX_backbuffer);
    }
};
void consume() {
    for(int i=ACTION_FIRST;i<ACTION_LAST;++i)sjoy.button[i]=0;
    hd_cross_pressed=hd_circle_pressed=hd_options_pressed=hd_any_button_pressed=false;
    hd_physical_pressed=0;
}
}
void ps5_campaign_selector() {
    fd_checkpoint("dmod: selector entered\n");
    std::vector<dmod::Installed> mods;
    std::string status;
    if(!dmod::discover_installed(FREEDINK_DATA_ROOT,mods,status))
        log_error("D-Mod discovery: %s",status.c_str());
    // Keep the development selector visible even when discovery failed.
    // A useful status is preferable to silently starting the campaign.
    if(mods.empty()&&status.empty())status="No valid D-Mod installation found";
    Menu menu;
    if(!menu.ready()){
        fd_checkpoint("dmod: selector resources unavailable\n");log_error("D-Mod selector resources unavailable");return;
    }
    fd_checkpoint("dmod: selector ready\n");
    int selected=0,top=0;
    constexpr int rows=7;
    const int count=static_cast<int>(mods.size())+1;
    bool armed=false;
    for(;;) {
        input_reset();
        SDL_Event event;
        while(SDL_PollEvent(&event)) {
            if(event.type==SDL_QUIT){consume();return;}
            input_update(&event);
        }
        check_joystick();
        if(!hd_physical_held&&!input_getscancodestate(SDL_SCANCODE_LCTRL))armed=true;
        if(sjoy.upd)selected=(selected+count-1)%count;
        if(sjoy.downd)selected=(selected+1)%count;
        if(sjoy.leftd)selected=std::max(0,selected-rows);
        if(sjoy.rightd)selected=std::min(count-1,selected+rows);
        if(selected<top)top=selected;
        if(selected>=top+rows)top=selected-rows+1;
        if(armed&&(hd_circle_pressed||hd_options_pressed||input_getscancodejustpressed(SDL_SCANCODE_ESCAPE))) {
            consume();return;
        }
        if(armed&&hd_cross_pressed) {
            if(selected==0 || paths_select_managed_dmod(mods[static_cast<std::size_t>(selected-1)].id)) {
                consume();return;
            }
            status="Installation or save directory unavailable";
            armed=false;
        }
        menu.background();
        menu.text("Select campaign",-1,70);
        for(int row=0;row<rows&&top+row<count;++row) {
            const int index=top+row;
            menu.row(index==0?"Original campaign":mods[static_cast<std::size_t>(index-1)].title,108+row*35,index==selected);
        }
        menu.text("Cross: Play    Circle: Original campaign",-1,373);
        if(!status.empty())menu.text(status,-1,400);
        menu.present();
        SDL_Delay(16);
    }
}
