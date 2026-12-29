#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_HD_INTERFACE
#include "hd_settings.h"
#include "graphics_stats.h"
#include "SDL_mixer.h"
#include "log.h"
#include <cstdio>
#include <cstring>
namespace {
// Asked for at each use: the drive is not known yet when static data is set up.
const char *audio_path() {return FD_DATA_PATH("/audio-settings-v1.cfg");}
const char *audio_temp() {return FD_DATA_PATH("/audio-settings-v1.cfg.tmp");}
}
void hd_audio_settings_load() {
    unsigned char data[7]={};
    int music=MIX_MAX_VOLUME, effects=MIX_MAX_VOLUME;
    FILE *f=fopen(audio_path(),"rb");
    if(f) {
        size_t n=fread(data,1,sizeof(data),f);
        bool valid=n==6 && !ferror(f) && !memcmp(data,"FDA1",4)
            && data[4]<=MIX_MAX_VOLUME && data[5]<=MIX_MAX_VOLUME;
        fclose(f);
        if(valid) {music=data[4]; effects=data[5];}
        else log_error("Invalid audio settings; using defaults");
    }
    Mix_VolumeMusic(music);
    Mix_MasterVolume(effects);
}
bool hd_audio_settings_save() {
    unsigned char data[]={'F','D','A','1',
        static_cast<unsigned char>(Mix_VolumeMusic(-1)),
        static_cast<unsigned char>(Mix_MasterVolume(-1))};
    FILE *f=fopen(audio_temp(),"wb");
    if(!f) return false;
    bool ok=fwrite(data,1,sizeof(data),f)==sizeof(data);
    if(fclose(f)!=0) ok=false;
    if(ok && rename(audio_temp(),audio_path())==0) return true;
    remove(audio_temp());
    return false;
}
namespace {
const char *video_path() {return FD_DATA_PATH("/video-settings-v1.cfg");}
const char *video_temp() {return FD_DATA_PATH("/video-settings-v1.cfg.tmp");}
bool wanted=false;
}
bool hd_truecolor_wanted() {return wanted;}
void hd_video_settings_load() {
    unsigned char data[6]={};
    FILE *f=fopen(video_path(),"rb");
    if(!f) return;
    size_t n=fread(data,1,sizeof(data),f);
    bool valid=n==5 && !ferror(f) && !memcmp(data,"FDV1",4) && data[4]<=1;
    fclose(f);
    if(valid) wanted=data[4]==1;
    else log_error("Invalid video settings; using defaults");
}
// Takes effect when the menu asks for a reload, or at the next start.
bool hd_video_settings_set(bool truecolor) {
    wanted=truecolor;
    unsigned char data[]={'F','D','V','1',static_cast<unsigned char>(wanted?1:0)};
    FILE *f=fopen(video_temp(),"wb");
    if(!f) return false;
    bool ok=fwrite(data,1,sizeof(data),f)==sizeof(data);
    if(fclose(f)!=0) ok=false;
    if(ok && rename(video_temp(),video_path())==0) return true;
    remove(video_temp());
    return false;
}
#ifdef __PROSPERO__
extern "C" {
struct ResolutionStatus {uint32_t width,height,pane_width,pane_height; uint64_t refresh; float inches; uint32_t reserved[4];};
int sceVideoOutOpen(int32_t user,int32_t type,int32_t index,const void *param);
int sceVideoOutClose(int32_t handle);
int sceVideoOutGetResolutionStatus(int32_t handle,ResolutionStatus *status);
int sceVideoOutGetOutputStatus(int32_t handle,void *status);
int sceVideoOutWaitVblank(int32_t handle);
}
static_assert(sizeof(ResolutionStatus)==48,"VideoOut resolution status");
#endif
// The picture follows the TV: 4K when the console sends 4K, else 1080p. The console scales either to any TV, so a wrong
// answer costs sharpness or speed, never the picture. "FDO1" + 0: always 1080p, 1: automatic (as without a file). v1 was the earlier test option.
namespace {
enum {FULL_HD,AUTOMATIC};
const char *output_path() {return FD_DATA_PATH("/output-settings-v2.cfg");}
const char *output_temp() {return FD_DATA_PATH("/output-settings-v2.cfg.tmp");}
const char *starting_path() {return FD_DATA_PATH("/output-4k-starting");}   // still there: the last 4K start did not get to a picture
int output=AUTOMATIC;           // as on disk
bool running_4k=false,starting_4k=false,asked=false;
#ifdef __PROSPERO__
// Before SDL opens the display: only one port at a time.
bool tv_size(int &w,int &h) {
    const int port=sceVideoOutOpen(0xff,0,0,nullptr);
    if(port<0) {graphics_log("tv: no answer, open=%08x",unsigned(port));return false;}
    ResolutionStatus s; int rc=-1,tries=0;
    do {memset(&s,0,sizeof(s));rc=sceVideoOutGetResolutionStatus(port,&s);} while((rc!=0 || !s.width) && ++tries<30 && sceVideoOutWaitVblank(port)==0);
    uint32_t o[32]={};              // 48 bytes are known; which of them name the signal is still to be learnt from two TVs
    const int orc=sceVideoOutGetOutputStatus(port,o);
    const int closed=sceVideoOutClose(port);
    graphics_log("tv: %ux%u pane %ux%u refresh=%llu rc=%08x tries=%d close=%08x",s.width,s.height,s.pane_width,s.pane_height,
        (unsigned long long)s.refresh,unsigned(rc),tries,unsigned(closed));
    graphics_log("tv: inches=%.1f reserved=%x,%x,%x,%x output rc=%08x %x %x %x %x %x %x %x %x %x %x %x %x",double(s.inches),
        s.reserved[0],s.reserved[1],s.reserved[2],s.reserved[3],unsigned(orc),o[0],o[1],o[2],o[3],o[4],o[5],o[6],o[7],o[8],o[9],o[10],o[11]);
    w=int(s.width); h=int(s.height);
    return rc==0;
}
#else
bool tv_size(int &w,int &h) {       // PC tests
    const char *t=SDL_getenv("FREEDINK_TV");
    return t && SDL_sscanf(t,"%dx%d",&w,&h)==2;
}
#endif
bool output_save(int value) {
    unsigned char data[]={'F','D','O','1',static_cast<unsigned char>(value)};
    FILE *f=fopen(output_temp(),"wb");
    if(!f) return false;
    bool ok=fwrite(data,1,sizeof(data),f)==sizeof(data);
    if(fclose(f)!=0) ok=false;
    if(ok && rename(output_temp(),output_path())==0) {output=value;return true;}
    remove(output_temp());
    return false;
}
}
bool hd_4k_begin() {
    if(asked) return running_4k;
    asked=true;
    unsigned char data[6]={};
    if(FILE *f=fopen(output_path(),"rb")) {
        if(fread(data,1,sizeof(data),f)==5 && !memcmp(data,"FDO1",4)) output=data[4]==FULL_HD?FULL_HD:AUTOMATIC;
        fclose(f);
    }
    int w=0,h=0;
    const bool known=tv_size(w,h);
    running_4k=output==AUTOMATIC && known && w>=3840 && h>=2160;
    if(running_4k) {
        if(FILE *f=fopen(starting_path(),"rb")) {fclose(f);running_4k=false;graphics_log("output: the last start in 4K failed, 1080p this time");remove(starting_path());}
        else if(FILE *g=fopen(starting_path(),"wb")) {fclose(g);starting_4k=true;}
    }
    graphics_log("output: %s, setting=%s",running_4k?"3840x2160":"1920x1080",output==AUTOMATIC?"automatic":"1080p");
    return running_4k;
}
void hd_4k_works() {if(starting_4k) {starting_4k=false;remove(starting_path());}}
void hd_4k_failed() {running_4k=false;hd_4k_works();}
bool hd_4k_running() {return running_4k;}
bool hd_output_automatic() {return output==AUTOMATIC;}
bool hd_output_set(bool automatic) {return output_save(automatic?AUTOMATIC:FULL_HD);}
#endif
