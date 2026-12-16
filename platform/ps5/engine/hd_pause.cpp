// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_pause.h"
#include "hd_resources.h"
#include "game_choice.h"
#include "dinkc.h"
#include "paths.h"

bool hd_pause_render(SDL_Surface *target) {
    // Only the initial, untitled escape menu. Other DinkC choices remain classic.
    const auto &c = game_choice;
    if (!target || target->w != 640 || target->h != 480 ||
        !paths_getdmoddir() || SDL_strcmp(paths_getdmoddir(), "/data/freedink/dink") || !c.active || c.script <= 0 || c.script >= MAX_SCRIPTS ||
        !rinfo[c.script] || !rinfo[c.script]->name ||
        SDL_strcasecmp(rinfo[c.script]->name, "escape") ||
        c.buffer[0] || c.newy != -5000 || c.last != 6 ||
        c.cur_view != 1 || c.cur_view_end != 6 || c.cur < 1 || c.cur > 6)
        return false;
    static bool attempted = false;
    static hd::Font font = {};
    static SDL_Surface *panel = nullptr;
    static SDL_Surface *frame = nullptr;
    if (!attempted) {
        attempted = true;
        panel = hd::texture("/data/freedink/hd/interface/large/pop_up.rttex");
        if (panel && hd::font("/data/freedink/hd/interface/font_normalx2.rtfont", font))
            frame = SDL_CreateRGBSurfaceWithFormat(0, 570, 365, 32, SDL_PIXELFORMAT_RGBA32);
    }
    if (!frame || !panel || panel->w != 570 || panel->h != 365) return false;
    SDL_FillRect(frame, nullptr, 0);
    SDL_SetSurfaceBlendMode(panel, SDL_BLENDMODE_NONE);
    if (SDL_BlitSurface(panel, nullptr, frame, nullptr) < 0) return false;
    for (int i = 1; i <= 6; ++i) {
        const char *label = SDL_strcasecmp(c.line[i], "Quit to Windows") == 0 ? "Quit Game" : c.line[i];
        int width = font.text(label);
        if (width <= 0 || width > 460) return false;
        int y = 36 + (i-1)*48;
        if (i == c.cur) {
            SDL_Rect highlight = {34,y-4,502,42};
            SDL_FillRect(frame,&highlight,SDL_MapRGBA(frame->format,91,55,28,255));
            SDL_SetSurfaceColorMod(font.atlas,255,224,155);
        } else SDL_SetSurfaceColorMod(font.atlas,40,30,12);
        if (font.text(label, frame, (570-width)/2, y) < 0) return false;
    }
    SDL_SetSurfaceBlendMode(frame, SDL_BLENDMODE_BLEND);
    SDL_Rect dst = {35,28,570,365};
    return SDL_BlitSurface(frame,nullptr,target,&dst) == 0;
}

// Render the original title load choices without changing DinkC return values.
bool hd_load_render(SDL_Surface *target) {
    const auto &c=game_choice;
    if(!target || target->w!=640 || target->h!=480 ||
       !paths_getdmoddir() || SDL_strcmp(paths_getdmoddir(),"/data/freedink/dink") ||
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
        panel=hd::texture("/data/freedink/hd/interface/large/pop_up.rttex");
        if(panel && hd::font("/data/freedink/hd/interface/font_normal.rtfont",font))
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
