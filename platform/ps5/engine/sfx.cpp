#include "../data_root.h"
/**
 * Sound effects (not music) management

 * Copyright (C) 1997, 1998, 1999, 2002, 2003  Seth A. Robinson
 * Copyright (C) 2003  Shawn Betts
 * Copyright (C) 2005, 2007, 2008, 2009, 2014, 2015  Sylvain Beucler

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

#include <stdlib.h>
#include <string.h>  /* memset, memcpy */
#include <errno.h>

#include "SDL.h"
#include "SDL_mixer.h"
#ifdef FREEDINK_HD_INTERFACE
#include "hd_settings.h"
#endif
#include "live_sprites_manager.h"
#include "io_util.h"
#include "paths.h"
#include "log.h"
#include "math.h"
#include "sfx.h"
#include <fcntl.h>
#include <unistd.h>
#include <stdarg.h>
#include <stdio.h>
#include <atomic>
static std::atomic<unsigned> audio_callbacks[20], audio_bytes[20];
static void audio_log(const char *fmt, ...) {
 char buf[768]; int n=snprintf(buf,sizeof(buf),"%u ",SDL_GetTicks());
 if(n<0 || n>=int(sizeof(buf)-2)) return;
 va_list ap; va_start(ap,fmt); int k=vsnprintf(buf+n,sizeof(buf)-n-1,fmt,ap); va_end(ap);
 if(k<0)return; n+=k<int(sizeof(buf)-n-1)?k:int(sizeof(buf)-n-2); buf[n++]='\n';
 int fd=open(FD_DATA_PATH("/audio.log"),O_WRONLY|O_CREAT|O_APPEND,0666); if(fd>=0){write(fd,buf,n);close(fd);}
}

#include "log.h"

/* Sound - BGM */
int sound_on = 1;

/* Channel metadata */
#define NUM_CHANNELS 20
static struct
{
  /*bool*/int repeat;
  int owner;
  int survive;
  int cur_sound; /* Sound currently played in that channel */
  bool ambient; /* managed by sp_sound/map placement, not generic playsound */
  std::atomic<int> looping;
  std::atomic<int> finished;
} channelinfo[NUM_CHANNELS];


/* Sound metadata */
#define MAX_SOUNDS 100
static struct
{
  SDL_AudioSpec orig_spec;
  Uint32 orig_len;
  int pos_lastframe; /* index for the last frame */
  int pos_end; /* upper bound (pre-calculated for efficiency&simplicity) */
  SDL_AudioCVT cvt;
  Uint32 cvt_buf_len;
  Uint8 *loop_buf;
  bool save_machine_wav;
} registered_sounds[MAX_SOUNDS
#ifdef FREEDINK_HD_INTERFACE
    + 3
#endif
];


/* Hardware soundcard information */
static int hw_freq, hw_channels;
static Uint16 hw_format;

/* Fake buffer */
static Uint8* fake_buf = NULL;
static Uint32 fake_buf_len = 0;
static Mix_Chunk *fake_chunk = NULL;

static int SetVolume(int channel, int dx_volume);
static int SetPan(int channel, int dx_panning);
static void CleanupChannel(int channel);
static void FreeRegisteredSound(int index);

int get_pan(int h);
int get_vol(int h);


/**
 * Display a SDL audio-format in human-readable form
 **/
static const char *format2string(Uint16 format) {
  char *format_str = "Unknown";
  switch (format)
    {
    case AUDIO_U8: format_str = "U8"; break;
    case AUDIO_S8: format_str = "S8"; break;
    case AUDIO_U16LSB: format_str = "U16LSB"; break;
    case AUDIO_S16LSB: format_str = "S16LSB"; break;
    case AUDIO_U16MSB: format_str = "U16MSB"; break;
    case AUDIO_S16MSB: format_str = "S16MSB"; break;
    }
  return format_str;
}


/**
 * Frequency shift with linear interpolation
 * 
 * Techniques from Allegro's mixer.c
 * 
 * We'll assume 8bit is unsigned and 16bit is signed for simplicity
 * (common case)
 *
 * We'll also assume that the converted buffer is in the system's
 * endianness (there's no reason it shouldn't be) - still the code
 * portably handles LSB and MSB endianness alike.
 */
struct callback_data
{
  int pos; /* which sample (not frame) we're playing now, in 1/256th */
  int shift; /* position advance for 1 frame, in 1/256th */
  int sound; /* sound index */
  int channel; /* channel index */
};
static Uint8 *playback_buffer(int sound, int channel)
{
  return channelinfo[channel].looping && registered_sounds[sound].loop_buf ? registered_sounds[sound].loop_buf : registered_sounds[sound].cvt.buf;
}
static void callback_samplerate_cleanup(int chan, void *udata)
{
  free(udata);
}
static void callback_samplerate(int chan, void *stream, int len, void *udata)
{
  struct callback_data* data = (struct callback_data*)udata;
  audio_callbacks[chan].fetch_add(1,std::memory_order_relaxed);
  audio_bytes[chan].fetch_add(len,std::memory_order_relaxed);
  if (channelinfo[data->channel].finished == 1)
    return;

  /* printf("%d - %d/%d\n", len, data->pos>>8, registered_sounds[data->sound].pos_end>>8); */
  int pos_end = registered_sounds[data->sound].pos_end;
  int pos_lastframe = registered_sounds[data->sound].pos_lastframe;

  switch (registered_sounds[data->sound].cvt.dst_format)
    {
    case AUDIO_U8:
      if (hw_channels == 1)
	{
	  /* Unsigned 8bit mono */
	  Uint8 *buf = (Uint8*) playback_buffer(data->sound, data->channel);
	  Uint8 *pstream = (Uint8*)stream;
	  short silence = 128;
	  int bytesPerFrame = 1;
	  int i;
	  for (i = 0; i < len; i += bytesPerFrame)
	    {
	      int cur_index = data->pos >> 8;
	      Uint8 *pbuf = &buf[cur_index];
	      /* This frame (left and right channels)... */
	      Uint8 v1 = *(pbuf++);
	      /* and the next frame */
	      Uint8 v2;
	      if (data->pos < pos_lastframe)
		  v2 = *(pbuf++);
	      else
		  v2 = channelinfo[data->channel].looping ? buf[0] : silence;
	      
	      /* Compute interpolation based on progress (subpos) between v1
		 and v2 (measured between 0 and (1<<8)-1) */
	      int subpos = data->pos & ((1<<8) - 1); /* or: data->pos % 256 */
	      Uint8 v = (v1 * ((1<<8) - subpos) + v2 * subpos) >> 8;
	      *(pstream++) = v;
	      
	      data->pos += data->shift;
	      if (data->pos >= pos_end)
		{
		  if (!channelinfo[data->channel].looping)
		    {
		      channelinfo[data->channel].finished = 1;
		      break;
		    }
		  data->pos %= pos_end;
		}
	    }
 	}
      else if (hw_channels == 2)
	{
	  /* Unsigned 8bit stereo */
	  Uint8 *buf = (Uint8*) playback_buffer(data->sound, data->channel);
	  Uint8 *pstream = (Uint8*)stream;
	  short silence = 128;
	  int bytesPerFrame = 2;
	  int i;
	  for (i = 0; i < len; i += bytesPerFrame)
	    {
	      int cur_index = data->pos >> 8 << 1; /* x2 because stereo */
	      Uint8 *pbuf = &buf[cur_index];
	      /* This frame (left and right channels)... */
	      Uint8 v1l = *(pbuf++);
	      Uint8 v1r = *(pbuf++);
	      /* and the next frame */
	      Uint8 v2l, v2r;
	      if (data->pos < pos_lastframe)
		{
		  v2l = *(pbuf++);
		  v2r = *(pbuf++);
		}
	      else
		{
		  v2l = channelinfo[data->channel].looping ? buf[0] : silence;
		  v2r = channelinfo[data->channel].looping ? buf[1] : silence;
		}
	      
	      /* Compute interpolation based on progress (subpos) between v1
		 and v2 (measured between 0 and (1<<8)-1) */
	      int subpos = data->pos & ((1<<8) - 1); /* or: data->pos % 256 */
	      Uint8 vl = (v1l * ((1<<8) - subpos) + v2l * subpos) >> 8;
	      Uint8 vr = (v1r * ((1<<8) - subpos) + v2r * subpos) >> 8;
	      *(pstream++) = vl;
	      *(pstream++) = vr;
	      
	      data->pos += data->shift;
	      if (data->pos >= pos_end)
		{
		  if (!channelinfo[data->channel].looping)
		    {
		      channelinfo[data->channel].finished = 1;
		      break;
		    }
		  data->pos %= pos_end;
		}
	    }
	}
      break;
    case AUDIO_S16SYS:
      if (hw_channels == 1)
	{
	  /* Signed 16bit mono */
	  Sint16 *buf = (Sint16*) playback_buffer(data->sound, data->channel);
	  Sint16 *pstream = (Sint16*)stream;
	  short silence = 0;
	  int bytesPerFrame = 2;
	  int i;
	  for (i = 0; i < len; i += bytesPerFrame)
	    {
	      int cur_index = data->pos >> 8;
	      Sint16 *pbuf = &buf[cur_index];
	      /* This frame (left and right channels)... */
	      Sint16 v1 = *(pbuf++);
	      /* and the next frame */
	      Sint16 v2;
	      if (data->pos < pos_lastframe)
		  v2 = *(pbuf++);
	      else
		  v2 = channelinfo[data->channel].looping ? buf[0] : silence;
	      
	      /* Compute interpolation based on progress (subpos) between v1
		 and v2 (measured between 0 and (1<<8)-1) */
	      int subpos = data->pos & ((1<<8) - 1); /* or: data->pos % 256 */
	      Sint16 v = (v1 * ((1<<8) - subpos) + v2 * subpos) >> 8;
	      *(pstream++) = v;
	      
	      data->pos += data->shift;
	      if (data->pos >= pos_end)
		{
		  if (!channelinfo[data->channel].looping)
		    {
		      channelinfo[data->channel].finished = 1;
		      break;
		    }
		  data->pos %= pos_end;
		}
	    }
	}
      else if (hw_channels == 2)
	{
	  /* Signed 16bit stereo */
	  Sint16 *buf = (Sint16*) playback_buffer(data->sound, data->channel);
	  Sint16 *pstream = (Sint16*)stream;
	  short silence = 0;
	  int bytesPerFrame = 4;
	  int i;
	  for (i = 0; i < len; i += bytesPerFrame)
	    {
	      int cur_index = (data->pos >> 8) << 1; /* x2 because stereo */
	      Sint16 *pbuf = &buf[cur_index];
	      /* This frame (left and right channels)... */
	      Sint16 v1l = *(pbuf++);
	      Sint16 v1r = *(pbuf++);
	      /* and the next frame */
	      Sint16 v2l, v2r;
	      if (data->pos < pos_lastframe)
		{
		  v2l = *(pbuf++);
		  v2r = *(pbuf++);
		}
	      else
		{
		  v2l = channelinfo[data->channel].looping ? buf[0] : silence;
		  v2r = channelinfo[data->channel].looping ? buf[1] : silence;
		}
	      
	      /* Compute interpolation based on progress (subpos) between v1
		 and v2 (measured between 0 and (1<<8)-1) */
	      int subpos = data->pos & ((1<<8) - 1); /* or: data->pos % 256 */
	      Sint16 vl = (v1l * ((1<<8) - subpos) + v2l * subpos) >> 8;
	      Sint16 vr = (v1r * ((1<<8) - subpos) + v2r * subpos) >> 8;
	      *(pstream++) = vl;
	      *(pstream++) = vr;
	      
	      data->pos += data->shift;
	      if (data->pos >= pos_end)
		{
		  if (!channelinfo[data->channel].looping)
		    {
		      channelinfo[data->channel].finished = 1;
		      break;
		    }
		  data->pos %= pos_end;
		}
	    }
	}
      break;
    }
}

/**
 * Close channels that stopped playing
 */
void sfx_cleanup_finished_channels()
{
  static Uint32 last=0; Uint32 now=SDL_GetTicks();
  if(now-last>=5000){last=now; for(int c=0;c<NUM_CHANNELS;c++){unsigned calls=audio_callbacks[c].exchange(0), bytes=audio_bytes[c].exchange(0); if(calls) audio_log("callback_summary channel=%d calls=%u bytes=%u",c,calls,bytes);}}
  int i = 0;
  for (i = 0; i < NUM_CHANNELS; i++)
    {
      if (channelinfo[i].finished == 1)
	Mix_HaltChannel(i);
    }
}



/**
 * Load sounds from the standard paths. Sound is converted to the
 * current hardware (soundcard) format so that sound rate can be
 * altered with minimal overhead when playing the sound.
 */
// Prepare only named save-machine assets, outside the audio callback.
static void prepare_save_loop(int index)
{
  auto &sound = registered_sounds[index];
  if (sound.cvt.dst_format != AUDIO_S16SYS || hw_channels < 1 || hw_channels > 2) return;
  const int frames = sound.pos_end >> 8;
  const int n = (int)round(sound.orig_spec.freq * .005);
  if (n < 2 || frames < 2*n || sound.cvt.len_cvt < frames*hw_channels*2) return;
  Uint8 *copy = (Uint8*)malloc(sound.cvt.len_cvt);
  if (!copy) return;
  memcpy(copy, sound.cvt.buf, sound.cvt.len_cvt);
  Sint16 *pcm = (Sint16*)copy;
  for (int c=0; c<hw_channels; ++c) {
    double delta = (pcm[(frames-1)*hw_channels+c] - pcm[c]) / 2.0;
    for (int i=0; i<n; ++i) {
      double w = (1+cos(3.141592653589793*i/(n-1)))/2;
      int a=i*hw_channels+c, b=(frames-1-i)*hw_channels+c;
      long x=lround(pcm[a]+w*delta), y=lround(pcm[b]-w*delta);
      pcm[a]=(Sint16)(x < -32768 ? -32768 : x > 32767 ? 32767 : x);
      pcm[b]=(Sint16)(y < -32768 ? -32768 : y > 32767 ? 32767 : y);
    }
  }
  sound.loop_buf=copy;
}

int CreateBufferFromWaveFile(char* filename, int index)
{
  /* Open the wave file */
  char path[150];
  FILE* in = NULL;

  audio_log("load_request index=%d file=%s",index,filename);
  sprintf(path, "sound/%s", filename);
  in = paths_dmodfile_fopen(path, "rb");
  if (in == NULL)
    in = paths_fallbackfile_fopen(path, "rb");
  if (in == NULL)
    {
      audio_log("file_open_failed index=%d file=%s error=%s",index,filename,strerror(errno));
      log_debug("CreateBufferFromWaveFile: %s", strerror(errno));
      return 0;
    }

  SDL_RWops* rwops = SDL_RWFromFP(in, /*autoclose=*/SDL_TRUE);
  if(!rwops){audio_log("rw_failed index=%d error=%s",index,SDL_GetError()); fclose(in); return 0;}
  int result=CreateBufferFromWaveFile_RW(rwops, 1, index); audio_log("load_result index=%d file=%s result=%d",index,filename,result); if(result && SDL_strcasecmp(filename,"save.wav")==0) { registered_sounds[index].save_machine_wav = true; prepare_save_loop(index); } return result;
}
static int load_wave_internal(SDL_RWops* rwops, int rwfreesrc, int index);
int CreateBufferFromWaveFile_RW(SDL_RWops* rwops, int rwfreesrc, int index)
{
    if(index<0 || index>=MAX_SOUNDS) {
        if(rwfreesrc && rwops) SDL_RWclose(rwops);
        return 0;
    }
    return load_wave_internal(rwops,rwfreesrc,index);
}
static int load_wave_internal(SDL_RWops* rwops, int rwfreesrc, int index)
{
  SDL_AudioSpec wav_spec;
  Uint8 *wav_buf;
  Uint32 wav_len;

  // Safety check
  if (index < 0 || index >= int(sizeof(registered_sounds)/sizeof(registered_sounds[0])))
    {
      log_error("SCRIPTING ERROR: sound index %d is too big.", index);
      return 0;
    }

  // Free previous sound if necessary
  FreeRegisteredSound(index);


  if (SDL_LoadWAV_RW(rwops, rwfreesrc, &wav_spec, &wav_buf, &wav_len) == NULL)
    {
      audio_log("decode_failed index=%d error=%s",index,SDL_GetError());
      log_error("Could not open sound file: %s", SDL_GetError());
      return 0;
    }
  audio_log("decoded index=%d freq=%d format=%x channels=%d bytes=%u",index,wav_spec.freq,wav_spec.format,wav_spec.channels,wav_len);
  log_info("frequency=%dHz\tformat=%s\tchannels=%d\tlength=%d bytes",
	   wav_spec.freq, format2string(wav_spec.format),
	   wav_spec.channels, wav_len);


  /* Converting some WAV data to hardware format - except for sample
     rate, which we will do better after that. */
  /* TODO: testing with a sine.wav, I saw that stereo->mono (2->1
     channels) conversion works quite bad - maybe we should it
     ourselves too. AFAICS this case is not handled by
     SDL_audiocvt.c. */
  SDL_AudioCVT cvt;
  int ret;
  
  /* Build AudioCVT */
  ret = SDL_BuildAudioCVT(&cvt,
			  wav_spec.format, wav_spec.channels, wav_spec.freq,
			  hw_format, hw_channels, wav_spec.freq);
  
  /* Check that the convert was built */
  if (ret == -1) {
    log_error("Couldn't build converter: %s", SDL_GetError());
    audio_log("converter_failed index=%d error=%s",index,SDL_GetError()); SDL_FreeWAV(wav_buf); return 0;
  }

  /* Setup for conversion */
  Uint32 cvt_buf_len = wav_len*cvt.len_mult;
  cvt.buf = (Uint8 *)malloc(cvt_buf_len);
  if(!cvt.buf){audio_log("allocation_failed index=%d bytes=%u",index,cvt_buf_len); SDL_FreeWAV(wav_buf); return 0;}
  cvt.len = wav_len;
  memcpy(cvt.buf, wav_buf, wav_len);
  
  /* We can delete to original WAV data now */
  SDL_FreeWAV(wav_buf);

  
  /* And now we're ready to convert */
  ret = SDL_ConvertAudio(&cvt);
  if (ret == -1) {
    audio_log("conversion_failed index=%d error=%s",index,SDL_GetError());
    log_error("Couldn't convert audiox: %s", SDL_GetError());
    free(cvt.buf); return 0;
  }
  
  /* Work-around: if no conversion is needed, format is not specified: */
  if (cvt.needed == 0)
    cvt.dst_format = wav_spec.format;

  /* Converted audio is now in cvt.buf */
  /*printf("CVT\t\tinfo: frequency=?Hz\tformat=%s\tchannels=??\tlength=%d bytes\n",
      format2string(cvt.dst_format), cvt.len_cvt);*/

  /* Precompute the sound bounds */
  /* Last byte in hw_format is the number of bits per sample: */
  int wav_bytesPerSample = (wav_spec.format & 0xFF) / 8;
  int pos_end = ((wav_len / wav_bytesPerSample) / wav_spec.channels) << 8; /* number of frames */
  int pos_lastframe = (((wav_len / wav_bytesPerSample) / wav_spec.channels) - 1) << 8;

  audio_log("converted index=%d bytes=%d format=%x frames=%d",index,cvt.len_cvt,cvt.dst_format,pos_end>>8);
  registered_sounds[index].orig_spec = wav_spec;
  registered_sounds[index].orig_len = wav_len;
  registered_sounds[index].cvt = cvt;
  registered_sounds[index].cvt_buf_len = cvt_buf_len;
  registered_sounds[index].pos_end = pos_end;
  registered_sounds[index].pos_lastframe = pos_lastframe;
  
  return 1;
}

/**
 * Return the channel that plays the specified sound, or -1 if not
 * found
 */
int get_channel(int sound) {
  int i;
  /* Check all channels to see if it is playing the sound */
  for (i = 0; i < NUM_CHANNELS; i++)
    {
      if (channelinfo[i].cur_sound == sound && Mix_Playing(i))
        return i;
    }
  return -1;
}

/**
 * Is the specified sound currently playing?
 * 
 * Only used in pig_brain(), could be removed maybe.
 */
int playing(int sound)
{
  if (sound >= MAX_SOUNDS)
    {
      log_error("Attempting to get the status of sound %d (> MAX_SOUNDS=%d)",
		sound, MAX_SOUNDS);
      return 0;
    }

  return (get_channel(sound) != -1);
}
        

/**
 * Kill repeating sounds except the ones that survive
 */
void kill_repeat_sounds(void)
{
  int i;
  if (!sound_on)
    return;
  
  log_info("Killing repeating sound");

  for (i = 0; i < NUM_CHANNELS; i++)
    {
      // Msg("Bank #%d: repeat=%d, owner=%d, survive=%d", i,
      //   soundinfo[i].repeat, soundinfo[i].owner, soundinfo[i].survive);
      if (channelinfo[i].repeat && (channelinfo[i].owner == 0)
          && (channelinfo[i].survive == 0))
        {
          Mix_HaltChannel(i);
	  log_info("Killed repeating sound %d", i);
          channelinfo[i].repeat = 0;
        }
    }
}

/**
 * Kill all repeating sounds, even the ones that survive (used from
 * DinkC's restart_game() and load_game())
 */
void kill_repeat_sounds_all(void)
{
  int i;
  if (!sound_on)
    return;
  
  for (i = 0; i < NUM_CHANNELS; i++)
    {
      if (channelinfo[i].repeat && (channelinfo[i].owner == 0))
        {
          Mix_HaltChannel(i);
          channelinfo[i].repeat = 0;
        }
    }
}

/**
 * Kill one sound
 */
void kill_this_sound(int channel)
{
  Mix_HaltChannel(channel);
}

/**
 * Called by update_frame()
 *
 * If sound is active, refreshed pan&vol for 3D effect.
 *
 * If repeating and sprite.sound==0 and sprite.owner!=0 -> stop sound
 * If sprite.active==0 and sprite.owner!=0 -> stop sound
 */
void update_sound(void)
{
  int i;

  if (!sound_on)
    return;
  
  for (i = 0; i < NUM_CHANNELS; i++)
    {
      if (channelinfo[i].repeat && (channelinfo[i].owner != 0))
	{
	  if ((spr[channelinfo[i].owner].sound == 0)
	      || (!spr[channelinfo[i].owner].active) )
	    {
	      Mix_HaltChannel(i);
	      channelinfo[i].owner = 0;
	      channelinfo[i].repeat = 0;
	    }
	  else
	    {
	      SetPan(i, get_pan(channelinfo[i].owner));
	      SetVolume(i, get_vol(channelinfo[i].owner));
	    }
	}
      
      if (Mix_Playing(i))
	{
	  if (channelinfo[i].owner != 0)
	    {
	      if (!spr[channelinfo[i].owner].active)
		{
		  Mix_HaltChannel(i);
		}
	      else
		{
		  SetPan(i, get_pan(channelinfo[i].owner));
		  SetVolume(i, get_vol(channelinfo[i].owner));
		}
	    }
	}
    }
}


static int SoundPlayEffectChannel(int sound, int min, int plus, int sound3d, /*bool*/int repeat, int explicit_channel);

/**
 * Just play a sound, do not try to update sprites info or apply
 * effects
 */
void EditorSoundPlayEffect(int sound)
{
  /* Don't print warning if the sound isn't present - as sounds are
     played continuously when arrow keys are pressed */
  if (registered_sounds[sound].cvt.buf != NULL)
    SoundPlayEffectChannel(sound, registered_sounds[sound].orig_spec.freq, 0, 0, 0, 0);
}

/**
 * Play a sound previously loaded to memory (in registered_sounds)
 * - sound: sound index
 * - min: frequency (Hz)
 * - plus: max random frequency, to add to min
 * - sound3d: if != 0, sprite number whose location will be used for
 *   pseudo-3d effects (volume, panning)
 * - repeat: is sound looping?
 **/
int SoundPlayEffect(int sound, int min, int plus, int sound3d, /*bool*/int repeat)
{
  if(sound<0 || sound>=MAX_SOUNDS) return 0;
  return SoundPlayEffectChannel(sound, min, plus, sound3d, repeat, -1);
}
// The sprite's ambient property has one owned stream. Generic DinkC
// playsound calls are independent and must not be coalesced.
void sfx_set_sprite_ambient(int sprite, int sound)
{
  if (!sound_on || !SDL_WasInit(SDL_INIT_AUDIO) ||
      !lsm_isValidSprite(sprite) || !spr[sprite].active)
    return;
  // FD-AUD-01: silence only the original campaign save-machine ambient.
  // Keep the sprite property and all ordinary playsound calls unchanged.
  const char *campaign = paths_getdmoddir();
  if (sound == 34 && registered_sounds[sound].save_machine_wav &&
      campaign && !strcmp(campaign, FD_DATA_PATH("/dink")) &&
      (spr[sprite].seq == 449 || spr[sprite].pseq == 449)) {
    audio_log("save_machine_ambient_suppressed sprite=%d", sprite);
    sound = 0;
  }
  int keep = -1;
  for (int i = 0; i < NUM_CHANNELS; ++i)
    if (channelinfo[i].ambient && channelinfo[i].owner == sprite && Mix_Playing(i))
      {
        if (sound > 0 && channelinfo[i].cur_sound == sound && keep < 0)
          keep = i;
        else
          Mix_HaltChannel(i);
      }
  if (sound > 0 && keep < 0)
    {
      int bank = SoundPlayEffect(sound, 22050, 0, sprite, 1);
      if (bank > 0) channelinfo[bank - 1].ambient = true;
    }
}

// A numeric sprite slot may be reused before update_sound runs. Release
// all sounds owned by the retiring sprite while the identity is still valid.
void sfx_stop_sprite(int sprite)
{
  if (!sound_on || !SDL_WasInit(SDL_INIT_AUDIO) || !lsm_isValidSprite(sprite))
    return;
  for (int i = 0; i < NUM_CHANNELS; ++i)
    if (channelinfo[i].owner == sprite && Mix_Playing(i))
      Mix_HaltChannel(i);
}

/**
 * SoundPlayEffect_Channel_ allows to specify an explicit audio
 * channel, which in turns allows the editor to only use one channel
 * for everything (when you move the mouse with the keyboard, you'll
 * hear a series of close 'ticks', but they won't overlap each
 * others). The rest of the time, the game will just pass '-1' for the
 * channel, so the first available channel (among NUM_CHANNELS useable
 * simultaneously) will be selected.
 */
static int SoundPlayEffectChannel(int sound, int min, int plus, int sound3d, /*bool*/int repeat, int explicit_channel)
{
  int channel;
  audio_log("play_request sound=%d freq=%d plus=%d owner=%d repeat=%d",sound,min,plus,sound3d,repeat);
  // Safety check
  if (sound<0 || sound>=int(sizeof(registered_sounds)/sizeof(registered_sounds[0])) || registered_sounds[sound].cvt.buf == NULL)
    {
      audio_log("play_empty sound=%d",sound);
      log_warn("Attempting to play empty sound %d.", sound);
      return 0;
    }

  /* Sample rate / frequency */
  {
    /** Shift:
	hw_adjust = wave_freq / hw_freq;
	sample_rate_adjust = play_freq / wave_freq
	shift = hw_adjust * sample_rate_adjust = wave_freq/hw_freq * play_freq/wave_freq
	<<8 because we're using 1/256th units (poor man's double)
  */
    int play_freq;
    if (plus == 0)
      play_freq = min;
    else
      play_freq = (rand () % plus) + min;
    
    /* Compute how much we should advance in the original sound when we
       play one frame with hw_freq */
    int shift = ((int)round((double)play_freq / hw_freq * (1<<8)));
    /* printf("shift=%d (%d*64)\n", shift, shift>>8); */

    /* Fake buffer: we give an empty buffer to SDL_mixer. We won't
       actually play from that buffer though, as the audio buffer will
       be generated in callback_samplerate(). That function will also
       take care of updating the channelinfo when it's finished (and
       should be cleaned from a non-callback function). */
    Mix_Chunk *chunk = fake_chunk;
    
    if(!chunk){audio_log("chunk_failed sound=%d error=%s",sound,Mix_GetError());return 0;}
    channel = Mix_PlayChannel(explicit_channel, chunk, -1);
    if (channel < 0)
      {
        audio_log("play_failed sound=%d error=%s",sound,Mix_GetError());
	log_error("Mix_PlayChannel: Error playing sound %d - %s",
		  sound, Mix_GetError());
	return 0;
      }
    Mix_Pause(channel);
    channelinfo[channel].finished = 0;
    channelinfo[channel].looping = repeat;
    channelinfo[channel].ambient = false;

    struct callback_data *data = (struct callback_data*)calloc(1, sizeof(struct callback_data));
    if(!data){audio_log("callback_alloc_failed sound=%d channel=%d",sound,channel); Mix_HaltChannel(channel); return 0;}
    data->pos = 0;
    data->shift = shift;
    data->sound = sound;
    data->channel = channel;

    int effect=Mix_RegisterEffect(channel, callback_samplerate, callback_samplerate_cleanup, data);
    audio_log("effect_registration sound=%d channel=%d shift=%d result=%d error=%s",sound,channel,shift,effect,effect?"none":Mix_GetError());
    if(!effect){free(data);Mix_HaltChannel(channel);return 0;}

    channelinfo[channel].cur_sound = sound;
    Mix_Resume(channel);
    audio_log("play_started sound=%d channel=%d playing=%d",sound,channel,Mix_Playing(channel));
  }


  if (sound3d > 0)
    {
      SetPan(channel, get_pan(sound3d));
      SetVolume(channel, get_vol(sound3d));
    }


  channelinfo[channel].owner = sound3d;
  channelinfo[channel].repeat = repeat;
  channelinfo[channel].survive = 0;
  channelinfo[channel].cur_sound = sound;

  /* Return a non-zero channel */
  return channel+1;
}
        
/**
 * SoundStopEffect
 *
 * Stops the sound effect specified.
 * Returns TRUE if succeeded.
 */
int SoundStopEffect(int sound)
{
  int channel;

  if (sound >= MAX_SOUNDS)
    {
      log_error("Attempting to get stop sound %d (> MAX_SOUNDS=%d)",
		sound, MAX_SOUNDS);
      return 0;
    }

  channel = get_channel(sound);
  if (channel < 0)
    return 0;
  else
    return Mix_HaltChannel(channel); /* always returns 0 */
}


/**
 * InitSound
 *
 * Sets up the DirectSound object and loads all sounds into secondary
 * DirectSound buffers.  Returns -1 on error, or 0 if successful
 */
void sfx_init()
{
  if (!sound_on)
    return;

  sound_on = 0;

  audio_log("session_start");
  log_info("Initting sound");

  if (SDL_Init(SDL_INIT_AUDIO) == -1)
    {
      log_error("SDL_Init(SDL_INIT_AUDIO): %s", SDL_GetError());
      return;
    }

  /* Work-around to disable fluidsynth and fallback to TiMidity++: */
  /* TODO: allow user to set it at run-time */
  /* SDL_setenv("SDL_SOUNDFONTS="); */
  /* SDL_setenv("SDL_FORCE_SOUNDFONTS=1"); */

  /* To specify an alternate timidity.cfg */
  /* Cf. SDL2_mixer/timidity/config.h for defaults */
  /* SDL_setenv("TIMIDITY_CFG", "somewhere/timidity.cfg", 0); */

  /* MIX_DEFAULT_FREQUENCY is ~22kHz are considered a good default,
     44kHz is considered too CPU-intensive on older computers */
  /* MIX_DEFAULT_FORMAT is 16bit adapted to current architecture
     (little/big endian) */
  /* MIX_DEFAULT_CHANNELS is 2 => stereo, allowing panning effects */
  /* 1024 (chunk on which effects are applied) seems a good default,
     4096 is considered too big for SFX */
  int buf_samples = 1024;
  if (Mix_OpenAudio(MIX_DEFAULT_FREQUENCY, MIX_DEFAULT_FORMAT, MIX_DEFAULT_CHANNELS, buf_samples) == -1)
    {
      log_error("Mix_OpenAudio: %s", Mix_GetError());
      return;
    }

  /* Allocate channels (not mono/stereo, but the simultaneous sounds
     to be mixed, possibly with effects) */
  audio_log("channels allocated=%d",Mix_AllocateChannels(NUM_CHANNELS));
  Mix_ChannelFinished(CleanupChannel);

  /* Done with initialization */
  /* Avoid calling SDL_PauseAudio when using SDL_Mixer */
  /* SDL_PauseAudio(0); */
  
  /* Dump audio info */
  {
    log_info("Audio driver: %s", SDL_GetCurrentAudioDriver());

    int numtimesopened;
    numtimesopened = Mix_QuerySpec(&hw_freq, &hw_format, &hw_channels);
    audio_log("hardware driver=%s freq=%d format=%x channels=%d opened=%d",SDL_GetCurrentAudioDriver(),hw_freq,hw_format,hw_channels,numtimesopened);
    if (!numtimesopened)
      log_error("Mix_QuerySpec: %s", Mix_GetError());
    else
      log_info("Audio hardware info: frequency=%dHz\tformat=%s\tchannels=%d\topened=%d times",
	       hw_freq, format2string(hw_format), hw_channels, numtimesopened);
  }

  /* Test SDL_mixer capabilities */
  {
    int i, total;
    total = Mix_GetNumChunkDecoders();
    for (i = 0; i < total; i++)
      log_info("Audio chunk decoder: %s", Mix_GetChunkDecoder(i));

    // Set the bundled instrument configuration before opening TiMidity.
    if (!Mix_SetTimidityCfg(FD_DATA_PATH("/timidity/timidity.cfg")))
      log_error("Audio MIDI configuration: %s", Mix_GetError());
    const int requested_music = MIX_INIT_OGG | MIX_INIT_MID;
    const int initialized_music = Mix_Init(requested_music);
    if (!(initialized_music & MIX_INIT_MID))
      log_error("Audio dynload: MIDI unavailable: %s", Mix_GetError());
    total = Mix_GetNumMusicDecoders();
    int ogg_available = 0;
    for (i = 0; i < total; i++) {
      if (strcmp(Mix_GetMusicDecoder(i), "OGG") == 0)
	  ogg_available = 1;
      if (strcmp(Mix_GetMusicDecoder(i), "MP3") == 0)
	log_info("Audio music decoder: MP3 (MP3 is patented, prefer Ogg Vorbis!)");
      else
	log_info("Audio music decoder: %s", Mix_GetMusicDecoder(i));
    }
    if (!ogg_available)
      log_error("Audio music decoder: no Ogg support");

    int available;
    /* Don't mess with loading/unloading too much */
    /*
    available = Mix_Init(MIX_INIT_MOD);     // libmikmod
    log_info("Audio dynload: MOD        %s", available ? "ok" : Mix_GetError());
    available = Mix_Init(MIX_INIT_MODPLUG); // libmodplug
    log_info("Audio dynload: MODPLUG    %s", available ? "ok" : Mix_GetError());
    available = Mix_Init(MIX_INIT_FLUIDSYNTH);
    log_info("Audio dynload: FLUIDSYNTH %s", available ? "ok" : Mix_GetError());
    available = Mix_Init(MIX_INIT_FLAC);
    log_info("Audio dynload: FLAC       %s", available ? "ok" : Mix_GetError());
    available = Mix_Init(MIX_INIT_MP3);
    log_info("Audio dynload: MP3        %s", available ? "ok" : Mix_GetError());
    Mix_Quit();
    */
    available = Mix_Init(MIX_INIT_OGG);
    audio_log("decoder_init OGG flags=%x error=%s",available,(available&MIX_INIT_OGG)?"none":Mix_GetError());
    log_info("Audio dynload: OGG: %s", available ? "ok" : Mix_GetError());
    if (!available)
      log_error("Audio dynload: no Ogg support");

    // TODO: test MOD support (btw does mikmod and modplug conflict?)
  }

  /* Allocate fake buffer - use the same size as the audio buffer */
  fake_buf_len = buf_samples;
  fake_buf_len *= hw_channels;
  if (hw_format != AUDIO_U8 && hw_format != AUDIO_S8)
    /*  2 bytes per frame */
    fake_buf_len *= 2;
  fake_buf = (Uint8*)calloc(1, fake_buf_len);
  if(!fake_buf){audio_log("fake_buffer_failed bytes=%u",fake_buf_len); Mix_CloseAudio();Mix_Quit();return;}

  fake_chunk = Mix_QuickLoad_RAW(fake_buf, fake_buf_len);
  if (!fake_chunk) { free(fake_buf); fake_buf = NULL; Mix_CloseAudio(); Mix_Quit(); return; }

  /* No sound playing yet - initialize the lookup table: */

  int i;
  for (i = 0; i < NUM_CHANNELS; i++)
    {
      channelinfo[i].owner = channelinfo[i].repeat = channelinfo[i].survive = 0;
      channelinfo[i].cur_sound = -1;
      channelinfo[i].ambient = false;
      channelinfo[i].finished = 0;
      channelinfo[i].looping = 0;
    }

  /* No sound loaded yet - initialise the registered sounds: */
  memset(registered_sounds, 0, sizeof(registered_sounds));
  /* Make sure they won't be used: */
  for (i = 0; i < int(sizeof(registered_sounds)/sizeof(registered_sounds[0])); i++)
    registered_sounds[i].cvt.buf = NULL;

#ifdef FREEDINK_HD_INTERFACE
  // Restore persisted volumes before any music or effects can start.
  hd_audio_settings_load();
#endif
  sound_on = 1;
}

/**
 * Undoes everything that was done in a sfx_init call
 */
void sfx_quit(void)
{
  if (!sound_on)
    return;

  if (SDL_WasInit(SDL_INIT_AUDIO) == 0)
    return;

  /* Stops all SFX channels */
  Mix_HaltChannel(-1);
  
  /**
   * Frees up resources associated with a sound effect
   */
  int idxKill = 0;  
  for (; idxKill < int(sizeof(registered_sounds)/sizeof(registered_sounds[0])); idxKill++)
    FreeRegisteredSound(idxKill);

  Mix_ChannelFinished(NULL);
  if (fake_chunk) Mix_FreeChunk(fake_chunk);
  fake_chunk = NULL;
  free(fake_buf);
  fake_buf = NULL;

  Mix_Quit();
  Mix_CloseAudio();
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

/**
 * Print SFX memory usage
 */
void sfx_log_meminfo()
{
  int sum = 0;
  int i = 0;

  sum = 0;
  for (i = 0; i < MAX_SOUNDS; i++)
    {
      if (registered_sounds[i].cvt.buf != NULL)
	sum += registered_sounds[i].cvt_buf_len;
    }
  log_debug("Sounds   = %8d", sum);
}


/**
 * Free memory used by sound #'sound'
 */
static void FreeRegisteredSound(int sound)
{
  // Halt synchronously before releasing storage read by mixer effects.
  for (int i = 0; i < NUM_CHANNELS; ++i)
    if (channelinfo[i].cur_sound == sound)
      Mix_HaltChannel(i);
  if (registered_sounds[sound].cvt.buf != NULL)
    /* cvt.buf was malloc'd by us before. It's used both as source and
       destination by 'SDL_ConvertAudio', so it's not realloc'd in the
       process, and we use 'free' (and not a SDL-specific func): */
    free(registered_sounds[sound].cvt.buf);

  free(registered_sounds[sound].loop_buf);
  memset(&registered_sounds[sound], 0, sizeof (registered_sounds[sound]));
  /* Make sure it won't be reused: */
  registered_sounds[sound].cvt.buf = NULL;
}

/**
 * Reset channel state after playback (no chunk destruction in callback).
 */
static void CleanupChannel(int channel)
{
  // Shared silent chunk is owned by the game thread until shutdown.
  channelinfo[channel].finished = 0;
  channelinfo[channel].looping = 0;
  // cur_sound is owned by the game thread; stale entries are harmless
  // for halting, and are replaced on the next playback.

  /* Revert SetVolume and SetPan effects */
  // SDL_mixer removes effects after invoking the finished callback.
  Mix_Volume(channel, MIX_MAX_VOLUME);
}


/**
 * Set volume; dx_volume is [-10000;10000] in hundredth of dB
 */
static int SetVolume(int channel, int dx_volume)
{
  // SFX
  /* See doc/sound.txt for details */
  return Mix_Volume(channel, MIX_MAX_VOLUME * pow(10, ((double)dx_volume / 100) / 20));
}


/**
 * Set left/right balance; dx_panning is [-10000;10000] in hundredth
 * of dB, -ive is right channel attenuation, +ive is left channel
 * attenuation
 */
static int SetPan(int channel, int dx_panning)
{
  // SFX
  /* See doc/sound.txt for details */
  if (dx_panning > 0)
    return Mix_SetPanning(channel, 255 * pow(10, ((double)-dx_panning / 100) / 20), 255);
  else
    return Mix_SetPanning(channel, 255, 255 * pow(10, ((double)dx_panning / 100) / 20));
}


#ifdef FREEDINK_HD_INTERFACE
// Private slot beyond the DinkC-visible sound bank; normal mixer lifecycle.
void hd_interface_sound(int effect)
{
    if(!sound_on || !SDL_WasInit(SDL_INIT_AUDIO)) return;
    if(effect<0 || effect>2) return;
    const char *files[]={FD_DATA_PATH("/hd/audio/click.wav"),FD_DATA_PATH("/hd/audio/pause_open.wav"),FD_DATA_PATH("/hd/audio/pause_close.wav")};
    const int slot=MAX_SOUNDS+effect;
    if(!registered_sounds[slot].cvt.buf) {
        SDL_RWops *rw=SDL_RWFromFile(files[effect],"rb");
        if(!rw || !load_wave_internal(rw,1,slot)) return;
    }
    SoundPlayEffectChannel(slot,registered_sounds[slot].orig_spec.freq,0,0,0,-1);
}
void hd_title_click() { hd_interface_sound(0); }
#endif

/** DinkC procedures **/
/* BIG FAT WARNING: in DinkC, soundbank is channel+1
   (a.k.a. non-zero), and 0 means failure. */
int playsound(int sound, int min, int plus, int sound3d, int repeat)
{
  int soundbank = SoundPlayEffect(sound, min, plus, sound3d, repeat);
  return soundbank;
}
void sound_set_kill(int soundbank)
{
  if (soundbank < 1 || soundbank > NUM_CHANNELS) return;
  int channel = soundbank - 1;
  Mix_HaltChannel(channel);
}
void sound_set_survive(int soundbank, int survive)
{
  if (soundbank < 1 || soundbank > NUM_CHANNELS) return;
  int channel = soundbank - 1;
  channelinfo[channel].survive = survive;
}
void sound_set_vol(int soundbank, int volume)
{
  if (soundbank < 1 || soundbank > NUM_CHANNELS) return;
  int channel = soundbank - 1;
  SetVolume(channel, volume);
}


/* Sound - SFX */
int get_pan(int h)
{
  int pan = 0;
  int x1 = 320;
  
  //uncomment to allow math to be done from Dink's current location
  //x1 = spr[1].x;
  
  if (spr[h].active)
    {
      if (spr[h].x > x1) pan += (spr[h].x - x1) * 6;
      if (x1 > spr[h].x) pan -= (x1 - spr[h].x) * 6;
    }

  if (pan > 10000) pan = 10000;
  if (pan < -10000) pan = -10000;
  
  return(pan);
}

int get_vol(int h)
{
  int pan = 0;
  int pan2 = 0;
  
  if (spr[h].active)
    {
      if (spr[h].x > spr[1].x) pan -= (spr[h].x - spr[1].x) * 4;
      if (spr[1].x > spr[h].x) pan -= (spr[1].x - spr[h].x) * 4;
      if (spr[h].y > spr[1].y) pan2 -= (spr[h].y - spr[1].y) * 4;
      if (spr[1].y > spr[h].y) pan2 -= (spr[1].y - spr[h].y) * 4;
      
      //Msg("pan %d, pan2 %d", pan, pan2);
      if (pan2 < pan) pan = pan2;
    }
  
  if (pan > -100) pan = 0;
  if (pan < -10000) pan = -10000;
  
  return(pan);
}
