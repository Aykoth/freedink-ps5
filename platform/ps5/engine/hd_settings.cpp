#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_HD_INTERFACE
#include "hd_settings.h"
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
#endif
