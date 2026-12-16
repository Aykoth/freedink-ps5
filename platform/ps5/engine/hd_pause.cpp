// SPDX-License-Identifier: GPL-3.0-or-later
#include "hd_pause.h"
#include "hd_resources.h"
#include "game_choice.h"
#include "dinkc.h"

bool hd_pause_render(SDL_Surface *target) {
    // Only the initial, untitled escape menu. Other DinkC choices remain classic.
    const auto &c = game_choice;
    if (!target || target->w != 640 || target->h != 480 ||
        !c.active || c.script <= 0 || c.script >= MAX_SCRIPTS ||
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
        int width = font.text(c.line[i]);
        if (width <= 0 || width > 460) return false;
        int y = 36 + (i-1)*48;
        SDL_SetSurfaceColorMod(font.atlas, 255, 255, i == c.cur ? 255 : 160);
        if (font.text(c.line[i], frame, (570-width)/2, y) < 0) return false;
        if (i == c.cur) {
            SDL_Rect mark = {36,y+16,8,8};
            SDL_FillRect(frame,&mark,SDL_MapRGBA(frame->format,255,255,255,255));
        }
    }
    SDL_SetSurfaceBlendMode(frame, SDL_BLENDMODE_BLEND);
    SDL_Rect dst = {35,57,570,365};
    return SDL_BlitSurface(frame,nullptr,target,&dst) == 0;
}
