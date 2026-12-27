#include "../data_root.h"
/**
 * Background music (currently .midi's and audio CDs)

 * Copyright (C) 1997, 1998, 1999, 2002, 2003  Seth A. Robinson
 * Copyright (C) 2005, 2007, 2008, 2009, 2010, 2014, 2015  Sylvain Beucler

 * This file is part of GNU FreeDink

 * GNU FreeDink is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 3 of the
 * License, or (at your option) any later version.

 * GNU FreeDink is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.

 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see
 * <http://www.gnu.org/licenses/>.
 */

#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

/* CD functions */
#include "SDL.h"
/* MIDI functions */
#include "SDL_mixer.h"

#include <fcntl.h>
#include <unistd.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
static void audio_log(const char *fmt, ...) {
 char buf[768]; int n=snprintf(buf,sizeof(buf),"%u ",SDL_GetTicks());
 if(n<0 || n>=int(sizeof(buf)-2)) return;
 va_list ap; va_start(ap,fmt); int k=vsnprintf(buf+n,sizeof(buf)-n-1,fmt,ap); va_end(ap);
 if(k<0)return; n+=k<int(sizeof(buf)-n-1)?k:int(sizeof(buf)-n-2); buf[n++]='\n';
 int fd=open(FD_DATA_PATH("/audio.log"),O_WRONLY|O_CREAT|O_APPEND,0666); if(fd>=0){write(fd,buf,n);close(fd);}
}
#include <string.h>
#include <strings.h> /* strcasecmp */

#include "bgm.h"
#ifdef FREEDINK_HD_INTERFACE
#include "game_engine.h"
#endif
#include "io_util.h"
#include "str_util.h"
#include "paths.h"
#include "log.h"
#include "sfx.h" /* sound_on */

#ifdef FREEDINK_PSG_RUNTIME
extern "C" int fd_fluidsynth_songs; // counted by the patched SDL_mixer
#endif

/* Current background music (not cd) */
static Mix_Music *music_data = NULL;
static char* last_midi = NULL;
static bool last_midi_prefers_original = false;
static int loop_midi = 0;
#ifdef FREEDINK_HD_INTERFACE
static char pending_dmod_title_music[241] = {};
static bool playing_ini_title = false;
static bool loop_midi_explicit = false;
#endif
int midi_active = 1;

/*
 * MIDI functions
 */

/**
 * Returns whether the background music is currently playing
 */
int something_playing(void)
{
  return Mix_PlayingMusic();
}


#ifdef FREEDINK_HD_INTERFACE
const char *hd_current_music()
{
  return midi_active && music_data && Mix_PlayingMusic() && last_midi ? last_midi : "";
}
#endif

/**
 * Clean-up music when it's finished or manually halted
 */
static void release_music() {
  Mix_HookMusicFinished(NULL);
  Mix_HaltMusic();
  if(music_data){ audio_log("music_release"); Mix_FreeMusic(music_data); music_data=NULL; }
}
static int PlayMidiWithPreference(char *name, bool prefer_original) {
#ifdef FREEDINK_HD_INTERFACE
  // An explicit script request supersedes the deferred Dink.ini default.
  pending_dmod_title_music[0] = '\0';
#endif
  if(!sound_on) return 1;
  if(!name || !*name || strlen(name)>240) return 0;
#ifdef FREEDINK_HD_INTERFACE
  // HD's native menu uses 3.ogg, not the legacy start script's 1003.mid.
  char hd_menu_name[]="3.ogg";
  bool hd_menu=false;
  if((mode==0 || mode==1) && paths_getdmoddir() && !strcmp(paths_getdmoddir(),FD_DATA_PATH("/dink")) &&
     (!strcasecmp(name,"1003.mid") || !strcasecmp(name,"3.mid"))) {
    char *candidate=paths_dmodfile("sound/3.ogg");
    hd_menu=candidate && exist(candidate) && exist(FD_DATA_PATH("/hd/interface/ipad/bkgd_stone.rttex"));
    free(candidate);
    if(hd_menu) name=hd_menu_name;
  }
#endif
  if(last_midi && compare(last_midi,name) && last_midi_prefers_original == prefer_original && Mix_PlayingMusic()) return 1;
  char rel[256], ogg[256]; size_t len=strlen(name);
  bool alt=len>=4 && strcasecmp(name+len-4,".mid")==0;
  if(alt){strcpy(ogg,name);strcpy(ogg+len-4,".ogg");}
  static bool configured=false;
  if(!configured){
    const char *cfg=FD_DATA_PATH("/timidity/timidity.cfg");
    int fd=open(cfg,O_RDONLY); audio_log("midi_config_probe fd=%d",fd); if(fd>=0)close(fd);
    int rc=Mix_SetTimidityCfg(cfg); audio_log("midi_config result=%d error=%s",rc,rc?"none":Mix_GetError()); configured=rc!=0;
  }
  // Keep scope and codec precedence, but only select a playable file.
  Mix_Music *loaded = NULL;
  char *path = NULL;
  for (int scope=0; scope<2 && !loaded; ++scope)
    for (int variant=0; variant<(alt?2:1) && !loaded; ++variant) {
      snprintf(rel,sizeof(rel),"sound/%s",alt && variant==(prefer_original?1:0)?ogg:name);
      char *candidate=scope?paths_fallbackfile(rel):paths_dmodfile(rel);
      if (candidate && exist(candidate)) {
        audio_log("music_request name=%s path=%s",name,candidate);
        Uint32 t=SDL_GetTicks();
#ifdef FREEDINK_PSG_RUNTIME
        const int songs=fd_fluidsynth_songs;
#endif
        loaded=Mix_LoadMUS(candidate);
#ifdef FREEDINK_PSG_RUNTIME
        if (loaded && Mix_GetMusicType(loaded)==MUS_MID) audio_log("midi_player=%s",fd_fluidsynth_songs!=songs?"fluidsynth":"timidity");
#endif
        if (loaded) {
          path=candidate;
          audio_log("music_loaded path=%s type=%d elapsed=%u",path,(int)Mix_GetMusicType(loaded),SDL_GetTicks()-t);
          break;
        }
        audio_log("music_load_failed path=%s error=%s elapsed=%u",candidate,Mix_GetError(),SDL_GetTicks()-t);
      }
      free(candidate);
    }
  if (!loaded) {audio_log("music_missing_or_unplayable name=%s",name);return 0;}
  release_music();
  music_data=loaded;
  int loops=loop_midi?-1:1;
#ifdef FREEDINK_HD_INTERFACE
  // HD base campaign music is continuous; preserve classic/D-Mod policy.
  if(playing_ini_title && !loop_midi_explicit) loops=-1;
  if(hd_menu || (paths_getdmoddir() &&
      !strcmp(paths_getdmoddir(),FD_DATA_PATH("/dink")) &&
      exist(FD_DATA_PATH("/hd/interface/ipad/bkgd_stone.rttex")))) loops=-1;
#endif
  audio_log("music_loop_count=%d",loops);
  int rc=Mix_PlayMusic(music_data,loops);
  audio_log("music_play result=%d playing=%d volume=%d error=%s",rc,Mix_PlayingMusic(),Mix_VolumeMusic(-1),rc<0?Mix_GetError():"none");
  if(rc<0){release_music();free(path);return 0;}
  free(last_midi);last_midi=strdup(name);last_midi_prefers_original=prefer_original;free(path);return 1;
}

// A nonzero map assignment is an explicit request, not inheritance. If
// its asset is absent or unreadable, silence is preferable to the previous
// map's unrelated soundtrack. Ordinary script PlayMidi keeps its old policy.
int PlayMidi(char *name)
{
  return PlayMidiWithPreference(name, false);
}

void PlayMapMidi(char *name, bool prefer_original)
{
  // The base campaign's CD assignment 1016 has a different HD recording.
  // The user reference matches the original 16.mid. Keep ordinary scripts,
  // other map IDs, D-Mod overrides and same-ID fallback unchanged.
  const char *dir = paths_getdmoddir();
  const bool use_original = prefer_original && name &&
      !strcasecmp(name, "16.mid") && dir && !strcmp(dir, FD_DATA_PATH("/dink"));
  if (!PlayMidiWithPreference(name, use_original)) StopMidi();
}

#ifdef FREEDINK_HD_INTERFACE
void ps5_dmod_ini_music(char *name)
{
  if (paths_getdmoddir() && strcmp(paths_getdmoddir(), FD_DATA_PATH("/dink")) &&
      name && *name && strlen(name) < sizeof(pending_dmod_title_music)) {
    snprintf(pending_dmod_title_music,sizeof(pending_dmod_title_music),"%s",name);
    audio_log("dmod_title_music_deferred name=%s",pending_dmod_title_music);
  } else {
    PlayMidi(name); // preserve the validated original campaign's music path
  }
}
void ps5_dmod_ini_music_tick()
{
  if (!pending_dmod_title_music[0]) return;
  if (mode > 1) { pending_dmod_title_music[0] = '\0'; return; }
  if (mode != 1) return;
  char name[sizeof(pending_dmod_title_music)];
  memcpy(name,pending_dmod_title_music,sizeof(name));
  pending_dmod_title_music[0] = '\0';
  audio_log("dmod_title_music_start name=%s",name);
  playing_ini_title = true;
  PlayMidi(name);
  playing_ini_title = false;
}
#endif

/**
 * Pause midi file if we're not already paused
 */
/* TODO: should be used when player hits 'n' or alt+'n' - but I never
   got it to work in the original game */
int PauseMidi()
{
  Mix_PauseMusic();
  return 1;
}
	
/**
 * Resumes playing of a midi file
 */
/* TODO: should be used when player hits 'b' or alt+'b' - but I never
   got it to work in the original game */
int
ResumeMidi()
{
  Mix_ResumeMusic();
  return 1;
}


/**
 * Stops a midi file playing	
 */
// TODO: rename *Midi to *BGM (BackGround Music) - we may support
// background .ogg's in the future
// DinkC binding: stopmidi()
int StopMidi()
{
#ifdef FREEDINK_HD_INTERFACE
  pending_dmod_title_music[0] = '\0';
#endif
  release_music();
  return 1;
}

/**
 * Initialize BackGround Music (currently nothing to do, MIDI init is
 * done with SDL_INIT_AUDIO in sfx.c).
 */
void bgm_init(void)
{
}

void bgm_quit(void)
{
  release_music();
  if (last_midi != NULL)
    free(last_midi);
  last_midi = NULL;
}



/** DinkC procedures **/
void loopmidi(int arg_loop_midi)
{
#ifdef FREEDINK_HD_INTERFACE
  loop_midi_explicit = true;
#endif
  if (arg_loop_midi > 0)
    loop_midi = 1;
  else
    loop_midi = 0;
}
