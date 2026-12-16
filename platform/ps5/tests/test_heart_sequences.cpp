// Host-only BYOA regression. No game artwork is embedded or copied.
#include "SDL.h"
#include "SDL_image.h"
#include "IOGfxDisplay.h"
#include "ImageLoader.h"
#include "gfx_sprites.h"
#include "dinkini.h"
#include "io_util.h"
#include "packed_sprite_alpha.h"
#include "live_sprite.h"
#include "live_sprites_manager.h"
#include <cassert>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>

struct sp spr[MAX_SPRITES_AT_ONCE+1];
static std::string root;
int truecolor=0;
IOGfxDisplay* g_display=nullptr;
void xalloc_die(){abort();}
extern "C" void ps5_memory_checkpoint(const char*){}
extern "C" void fd_checkpoint(const char*){}
int PlayMidi(char*){return 0;}
char* paths_dmodfile(const char* p){char* f=strdup((root+"/"+p).c_str()); ciconvert(f); return f;}
char* paths_fallbackfile(const char* p){return paths_dmodfile(p);}
FILE* paths_dmodfile_fopen(const char* p,const char* mode){char* f=paths_dmodfile(p); FILE* file=fopen(f,mode);free(f);return file;}
FILE* paths_fallbackfile_fopen(const char* p,const char* mode){return paths_dmodfile_fopen(p,mode);}
struct Surface:IOGfxSurface {
 SDL_Surface* image;
 explicit Surface(SDL_Surface* s):IOGfxSurface(s->w,s->h),image(s){}
 ~Surface(){SDL_FreeSurface(image);}
 void fill_screen(int n,SDL_Color*) override {SDL_FillRect(image,nullptr,n);}
 int fillRect(const SDL_Rect*r,Uint8 a,Uint8 b,Uint8 c) override {return SDL_FillRect(image,r,SDL_MapRGB(image->format,a,b,c));}
 int blit(IOGfxSurface*s,const SDL_Rect*r,SDL_Rect*d) override {return SDL_BlitSurface(static_cast<Surface*>(s)->image,r,image,d);}
 int blitStretch(IOGfxSurface*s,const SDL_Rect*r,SDL_Rect*d) override {return blit(s,r,d);}
 int blitNoColorKey(IOGfxSurface*s,const SDL_Rect*r,SDL_Rect*d) override {return blit(s,r,d);}
 SDL_Surface* screenshot() override {return image;}
 unsigned int getMemUsage() override {return image->pitch*image->h;}
};
struct Display:IOGfxDisplay {
 Display():IOGfxDisplay(640,480,false,0){}
 void clear() override {}
 void flip(IOGfxSurface*,SDL_Rect*,bool,bool) override {}
 void onSizeChange(int,int) override {}
 IOGfxSurface* upload(SDL_Surface*s) override {
    SDL_SetSurfaceRLE(s,SDL_TRUE);
    assert(SDL_LockSurface(s)==0); SDL_UnlockSurface(s);
    return new Surface(s);
 }
 IOGfxSurface* allocBuffer(int w,int h) override {return new Surface(ImageLoader::newWithBlitFormat(w,h));}
 SDL_Surface* screenshot(SDL_Rect*) override {return nullptr;}
};
int main(int argc,char**argv) {
 assert(argc==2 || (argc==3 && std::string(argv[2])=="--stress")); root=argv[1]; Display disp;g_display=&disp;
 char* tile=paths_dmodfile("tiles/ts01.bmp"); SDL_Surface* pal=IMG_Load(tile);free(tile);
 assert(pal&&pal->format->palette&&pal->format->palette->ncolors==256);
 memcpy(GFX_ref_pal,pal->format->palette->colors,sizeof(GFX_ref_pal));SDL_FreeSurface(pal);
 ImageLoader::initBlitFormat(SDL_PIXELFORMAT_INDEX8);
 dinkini_init(1000);
 load_batch(false);
 if(argc==3 && std::string(argv[2])=="--stress"){
  for(int i=1;i<MAX_SEQUENCES;i++) if((i<52||i>54)&&i!=449) check_seq_status(i);
  int used=0;for(int i=1;i<MAX_SPRITES;i++)used+=GFX_k[i].k!=nullptr;
  printf("Other sequences used %d of %d slots before hearts and save machine\n",used,MAX_SPRITES-1);
 }
 const int sequences[]={52,53,54,449};
 for(int n:sequences) {
  check_seq_status(n);assert(seq[n].len==5);
  auto& q=seq[n];
  assert(q.frame[6]==q.frame[4]&&q.frame[7]==q.frame[3]&&q.frame[8]==q.frame[2]&&q.frame[9]==0);
  for(int frame=1;frame<=8;frame++){
    int slot=q.frame[frame];assert(slot>0&&slot<MAX_SPRITES&&GFX_k[slot].k);
    auto* surf=static_cast<Surface*>(GFX_k[slot].k)->image;
    Uint32 key; assert(SDL_GetColorKey(surf,&key)==0&&key==0);
    SDL_Surface* dest=ImageLoader::newWithBlitFormat(surf->w,surf->h);
    SDL_FillRect(dest,nullptr,0);assert(ps5_blit_packed_alpha(surf,nullptr,dest,nullptr)==0);
    int visible=0;for(int y=0;y<dest->h;y++)for(int x=0;x<dest->w;x++)visible+=((Uint8*)dest->pixels)[y*dest->pitch+x]!=0;
    assert(visible>0);
    printf("seq=%d frame=%d slot=%d %dx%d visible=%d delay=%d\n",n,frame,slot,surf->w,surf->h,visible,q.delay[frame]);
    SDL_FreeSurface(dest);
  }
  memset(&spr[1],0,sizeof(spr[1]));
  spr[1].seq=n;
  bool hitting=false;
  Uint32 tick=100;
  for(int frame=1;frame<=8;frame++){
    live_sprite_animate(1,tick,&hitting);
    assert(spr[1].pseq==n&&spr[1].pframe==frame);
    assert(getpic(1)==q.frame[frame]);
    tick+=q.delay[frame]+1;
  }
  live_sprite_animate(1,tick,&hitting);
  assert(spr[1].seq==0&&spr[1].pframe==8);
 }
 sprites_unload();dinkini_quit();SDL_FreeSurface(ImageLoader::blitFormat);
 puts("PASS: heart sequences 52–54 and save machine 449 decode, register aliases and blit nonempty pixels");
}
