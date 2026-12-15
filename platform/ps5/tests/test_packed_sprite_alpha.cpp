// Host regression test; optional argument is a user-supplied HD BMP frame.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "packed_sprite_alpha.h"
#include <SDL_image.h>
#include <cassert>
#include <cstdio>
#include <cstring>

static SDL_Surface *indexed(int w, int h) {
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0,w,h,8,SDL_PIXELFORMAT_INDEX8);
    assert(s);
    SDL_Color colors[256];
    for (int i=0;i<256;i++) colors[i] = {Uint8(i),Uint8(i),Uint8(i),255};
    assert(SDL_SetPaletteColors(s->format->palette,colors,0,256)==0);
    assert(SDL_FillRect(s,nullptr,200)==0);
    return s;
}
static Uint8 at(SDL_Surface *s,int x,int y) {
    return static_cast<Uint8 *>(s->pixels)[y*s->pitch+x];
}
int main(int argc,char **argv) {
    assert(SDL_Init(0)==0);
    SDL_Surface *raw=SDL_CreateRGBSurfaceWithFormat(0,5,1,32,SDL_PIXELFORMAT_RGBA32);
    assert(raw);
    const Uint8 pixels[]={255,255,255,255, 0,0,0,131, 0,0,0,255,
                          50,50,50,0, 128,128,128,255};
    std::memcpy(raw->pixels,pixels,sizeof(pixels));
    SDL_Surface *s=ps5_prepare_packed_alpha(raw,false,false);
    assert(s && static_cast<Uint8 *>(s->pixels)[3]==0);
    assert(static_cast<Uint8 *>(s->pixels)[7]==131);
    SDL_Surface *d=indexed(5,2);
    assert(ps5_blit_packed_alpha(s,nullptr,d,nullptr)==0);
    assert(at(d,0,0)==200 && at(d,1,0)==97 && at(d,2,0)==0 &&
           at(d,3,0)==200 && at(d,4,0)==128);
    assert(at(d,1,1)==200);
    // Exercise the surface configuration used by the PS5 software uploader.
    assert(SDL_SetSurfaceRLE(s,SDL_TRUE)==0);
    assert(SDL_LockSurface(s)==0); SDL_UnlockSurface(s);
    assert(SDL_FillRect(d,nullptr,200)==0);
    assert(ps5_blit_packed_alpha(s,nullptr,d,nullptr)==0);
    assert(at(d,0,0)==200 && at(d,1,0)==97 && at(d,4,0)==128);
    SDL_Surface *rgb=SDL_CreateRGBSurfaceWithFormat(0,5,1,32,SDL_PIXELFORMAT_RGB888);
    assert(rgb && SDL_FillRect(rgb,nullptr,SDL_MapRGB(rgb->format,200,200,200))==0);
    assert(ps5_blit_packed_alpha(s,nullptr,rgb,nullptr)==0);
    Uint8 rr,gg,bb;
    SDL_GetRGB(static_cast<Uint32 *>(rgb->pixels)[0],rgb->format,&rr,&gg,&bb);
    assert(rr==200 && gg==200 && bb==200);
    SDL_GetRGB(static_cast<Uint32 *>(rgb->pixels)[1],rgb->format,&rr,&gg,&bb);
    assert(rr>=95 && rr<=98 && gg==rr && bb==rr);
    SDL_FreeSurface(rgb);
    SDL_Rect clip={1,0,3,1}, dest={-1,0,0,0};
    assert(SDL_FillRect(d,nullptr,200)==0);
    SDL_SetClipRect(d,&clip);
    assert(ps5_blit_packed_alpha(s,nullptr,d,&dest)==0);
    assert(dest.x==1 && dest.w==3 && dest.h==1);
    assert(at(d,0,0)==200 && at(d,1,0)==0 && at(d,2,0)==200 &&
           at(d,3,0)==128 && at(d,4,0)==200);
    SDL_SetClipRect(d,nullptr);
    SDL_Rect sr={-1,0,3,1}, dr={0,1,0,0};
    assert(ps5_blit_packed_alpha(s,&sr,d,&dr)==0);
    assert(dr.x==1 && dr.w==2 && at(d,1,1)==200 && at(d,2,1)==97);
    SDL_FreeSurface(s);
    s=ps5_prepare_packed_alpha(raw,true,false);
    assert(s && static_cast<Uint8 *>(s->pixels)[7]==131 &&
           static_cast<Uint8 *>(s->pixels)[11]==0);
    SDL_FreeSurface(s);
    s=ps5_prepare_packed_alpha(raw,false,true);
    assert(s && static_cast<Uint8 *>(s->pixels)[3]==255);
    SDL_FreeSurface(s);

    // The wrapper must not alter the existing paletted SDL blit behavior.
    SDL_Surface *legacy=indexed(5,1), *control=indexed(5,1), *actual=indexed(5,1);
    const Uint8 old_pixels[]={0,20,55,200,255};
    std::memcpy(legacy->pixels,old_pixels,sizeof(old_pixels));
    SDL_SetColorKey(legacy,SDL_TRUE,0);
    assert(SDL_BlitSurface(legacy,nullptr,control,nullptr)==0);
    assert(ps5_blit_packed_alpha(legacy,nullptr,actual,nullptr)==0);
    assert(std::memcmp(control->pixels,actual->pixels,5)==0);
    SDL_FreeSurface(legacy); SDL_FreeSurface(control); SDL_FreeSurface(actual);
    SDL_FreeSurface(d); SDL_FreeSurface(raw);
    puts("Synthetic alpha, clipping, BLACK/LEFTALIGN and legacy palette checks passed.");

    if (argc==2) {
        raw=IMG_Load(argv[1]); assert(raw && raw->format->BitsPerPixel==32);
        s=ps5_prepare_packed_alpha(raw,false,false);
        assert(s && s->w==540 && s->h==330);
        int alpha[256]={};
        for (int y=0;y<s->h;y++) for (int x=0;x<s->w;x++)
            alpha[static_cast<Uint8 *>(s->pixels)[y*s->pitch+x*4+3]]++;
        assert(alpha[131]==92826 && alpha[0]==56346 && alpha[255]==29028);
        d=indexed(640,480);
        SDL_Rect bg={48,44,0,0};
        Uint64 before=SDL_GetPerformanceCounter();
        for (int i=0;i<60;i++) {
            SDL_FillRect(d,nullptr,200);
            assert(ps5_blit_packed_alpha(s,nullptr,d,&bg)==0);
        }
        double ms=1000.*(SDL_GetPerformanceCounter()-before)/SDL_GetPerformanceFrequency()/60.;
        printf("Actual HD BMP: %d transparent, %d translucent, %d opaque; %.3f ms/blit (host)\n",
               alpha[0],alpha[131],alpha[255],ms);
        SDL_FreeSurface(d); SDL_FreeSurface(s); SDL_FreeSurface(raw);
    }
    SDL_Quit();
}
