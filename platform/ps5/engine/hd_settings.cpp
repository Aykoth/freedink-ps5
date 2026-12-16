#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_HD_INTERFACE
#include "hd_settings.h"
#include "SDL_mixer.h"
#include "log.h"
#include <cstdio>
#include <cstring>
namespace {
const char *path=FD_DATA_PATH("/audio-settings-v1.cfg");
const char *temp=FD_DATA_PATH("/audio-settings-v1.cfg.tmp");
}
void hd_audio_settings_load() {
    unsigned char data[7]={};
    int music=MIX_MAX_VOLUME, effects=MIX_MAX_VOLUME;
    FILE *f=fopen(path,"rb");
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
    FILE *f=fopen(temp,"wb");
    if(!f) return false;
    bool ok=fwrite(data,1,sizeof(data),f)==sizeof(data);
    if(fclose(f)!=0) ok=false;
    if(ok && rename(temp,path)==0) return true;
    remove(temp);
    return false;
}
#endif
