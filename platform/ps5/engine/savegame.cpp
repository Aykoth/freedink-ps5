#include "../data_root.h"
/**
 * Load and save game progress

 * Copyright (C) 1997, 1998, 1999, 2002, 2003  Seth A. Robinson
 * Copyright (C) 2003, 2004, 2005, 2007, 2008, 2009, 2010, 2012, 2014, 2015  Sylvain Beucler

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

#include <string.h>

#include "game_engine.h"
#include "live_sprites_manager.h"
#include "DMod.h"
#include "dinkc.h"
#include "sfx.h"
#include "bgm.h"
#include "log.h"
#include "paths.h"
#include "ps5_save_paths.h"
#include "input.h"
#include "gfx.h"
#include "gfx_palette.h"
#include "ImageLoader.h"
#include "cheats.h"

#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <stdint.h>
#include <vector>
#include <limits>
#include <sys/stat.h>
static unsigned char save_buffer[400000];
static size_t save_pos, save_limit;
static bool save_bad;
static size_t mem_write(const void *p,size_t n,size_t count,FILE *) { size_t k=n*count; if(k>sizeof(save_buffer)-save_pos){save_bad=true;return 0;} memcpy(save_buffer+save_pos,p,k);save_pos+=k;return count; }
static size_t mem_read(void *p,size_t n,size_t count,FILE *) { size_t k=n*count; if(k>save_limit-save_pos){save_bad=true;memset(p,0,k);return 0;} memcpy(p,save_buffer+save_pos,k);save_pos+=k;return count; }
static void mem_num(uint32_t n,int k,FILE *f){unsigned char b[4];for(int i=0;i<k;i++)b[i]=n>>(8*i);mem_write(b,k,1,f);}
static uint32_t mem_get(int k,FILE *f){unsigned char b[4]={};mem_read(b,k,1,f);uint32_t n=0;for(int i=0;i<k;i++)n|=uint32_t(b[i])<<(8*i);return n;}
static int mem_putc(int n,FILE *f){mem_num(n,1,f);return n;}
static int mem_getc(FILE *f){return mem_get(1,f);}
static bool load_buffer(int num) {
  save_limit=0;save_pos=0;save_bad=false;
  if (!ps5_save_scope.read_slot(num,save_buffer,sizeof(save_buffer),save_limit))
    return false;
  const size_t minimum=796+769*404+72+(MAX_VARS-1)*32+32+500+150+
      (GFX_TILES_NB_SETS+1)*50+3000;
  log_error("PS5 save read slot=%d bytes=%zu minimum=%zu",num,save_limit,minimum);
  return save_limit>=minimum && save_limit<sizeof(save_buffer);
}
static bool store_buffer(int num) {
  const bool ok=!save_bad && ps5_save_scope.write_slot(num,save_buffer,save_pos);
  log_error("PS5 save write slot=%d bytes=%zu result=%d",num,save_pos,ok);
  return ok;
}
#ifdef FREEDINK_HD_INTERFACE
#include "hd_controller.h"
#include "quick_save.h"
#include "wide.h"
extern const char *hd_current_music();
// Read-only preflight for the base campaign's ten normal save slots and its quick save.
int hd_latest_save()
{
  if (!ps5_save_scope.is_base()) return 0;
  int best=0;
  time_t newest=0;
  for(int n=1;n<=11;++n) {
    const int slot=n==11?int(QUICK_SLOT):n;
    struct stat st;
    if(!ps5_save_scope.stat_slot(slot,st) || !load_buffer(slot)) continue;
    if(save_limit!=326048 || (save_buffer[0]!=107 && save_buffer[0]!=108) ||
       save_buffer[1] || save_buffer[2] || save_buffer[3]) continue;
    // Validate the global player map before the loader indexes the map array.
    bool map_ok=false;
    const size_t vars=796+769*404+76;
    for(int i=0;i<MAX_VARS-1;++i) {
      const unsigned char *v=save_buffer+vars+i*32;
      if(v[28] && !memcmp(v+4,"&player_map",12)) {
        unsigned map=unsigned(v[0])|(unsigned(v[1])<<8)|(unsigned(v[2])<<16)|(unsigned(v[3])<<24);
        map_ok=map>=1 && map<=768;
        break;
      }
    }
    if(!map_ok) continue;
    if(!best || st.st_mtime>newest) {best=slot;newest=st.st_mtime;}
  }
  return best;
}
static bool hd_music_save_enabled()
{
  return paths_getdmoddir() &&
      !strcmp(paths_getdmoddir(), FD_DATA_PATH("/dink"));
}
static const char hd_music_magic[8] = {'F','D','B','G','M','0','1',0};
#endif

/*bool*/int add_time_to_saved_game(int num)
{
  if (!ps5_save_scope.is_base()) {
    // Do not alter the inode behind an isolated save in place when kernel
    // link-count metadata is unknown. Avoid the shared save_buffer: load_game
    // may already have read a different slot into it.
    std::vector<unsigned char> metadata(sizeof(save_buffer));
    size_t length=0;
    if (!ps5_save_scope.read_slot(num,metadata.data(),metadata.size(),length) ||
        length<204 || length>=metadata.size()) return 0;
    uint32_t minutes=uint32_t(metadata[200])|(uint32_t(metadata[201])<<8)|
        (uint32_t(metadata[202])<<16)|(uint32_t(metadata[203])<<24);
    time_t ct;time(&ct);
    const double elapsed=difftime(ct,time_start)/60;
    if(elapsed>0) {
      const double maximum=double(std::numeric_limits<int32_t>::max());
      const double sum=double(minutes)+elapsed;
      minutes=static_cast<uint32_t>(sum>maximum?maximum:sum);
    }
    for(int i=0;i<4;++i)metadata[200+i]=static_cast<unsigned char>(minutes>>(8*i));
    return ps5_save_scope.write_slot(num,metadata.data(),length)?1:0;
  }
  FILE *f = NULL;

  f = paths_savegame_fopen(num, "rb");
  if (!f)
    {
      log_error("Couldn't load save game %d", num);
      return /*false*/0;
    }

  int minutes = 0;
  int minutes_offset = 200;
  fseek(f, minutes_offset, SEEK_SET);
  minutes = read_lsb_int(f);
  fclose(f);
  
  //great, now let's resave it with added time
  log_info("Ok, adding time.");
  time_t ct;
  
  time(&ct);
  minutes += (int) (difftime(ct,time_start) / 60);
  
  f = paths_savegame_fopen(num, "rb+");
  if (f)
    {
      fseek(f, minutes_offset, SEEK_SET);
      write_lsb_int(minutes, f);
      fclose(f);
    }
  log_info("Wrote it.(%d of time)", minutes);
  
  return /*true*/1;
}


/*bool*/int load_game(int num)
{
  if (!load_buffer(num)) { log_error("PS5 incomplete or unreadable save %d",num); return 0; }
#if defined(FREEDINK_ACCELERATED) && defined(FREEDINK_HD_INTERFACE)
  wide_forget();
#endif

  char skipbuf[10000]; // more than any fseek we do
  char dinkdat[50] = "";
  char mapdat[50] = "";
  
  FILE *f = NULL;
  
  //lets get rid of our magic and weapon scripts
  if (weapon_script != 0)
    {
      if (locate(weapon_script, "DISARM"))
	{
	  run_script(weapon_script);
	}
    }

  if (magic_script != 0 && locate(magic_script, "DISARM"))
    run_script(magic_script);

  bow.active = /*false*/0;
  weapon_script = 0;
  magic_script = 0;
  midi_active = /*true*/1;
  
  if (last_saved_game > 0)
    {
      log_info("Modifying saved game.");
      if (!add_time_to_saved_game(last_saved_game))
	log_error("Error modifying saved game.");
    }
  StopMidi();
  
  /* Portably load struct player_info play from disk */
  int i = 0;
  // TODO: check 'version' field and warn/upgrade/downgrade if
  // savegame version != dversion
  mem_read(skipbuf, 4, 1, f);
  mem_read(skipbuf, 77+1, 1, f); // skip save_game_info, cf. save_game_small(...)
  mem_read(skipbuf, 118, 1, f); // unused
  // offset 200
  play.minutes = (int)mem_get(4, f);
  spr[1].x = (int)mem_get(4, f);
  spr[1].y = (int)mem_get(4, f);
  mem_read(skipbuf, 4, 1, f); // unused 'die' field
  spr[1].size = (int)mem_get(4, f);
  spr[1].defense = (int)mem_get(4, f);
  spr[1].dir = (int)mem_get(4, f);
  spr[1].pframe = (int)mem_get(4, f);
  spr[1].pseq = (int)mem_get(4, f);
  spr[1].seq = (int)mem_get(4, f);
  spr[1].frame = (int)mem_get(4, f);
  spr[1].strength = (int)mem_get(4, f);
  spr[1].base_walk = (int)mem_get(4, f);
  spr[1].base_idle = (int)mem_get(4, f);
  spr[1].base_hit = (int)mem_get(4, f);
  spr[1].que = (int)mem_get(4, f);
  // offset 264

  // skip first originally unused mitem entry
  mem_read(skipbuf, 20, 1, f);
  for (i = 0; i < NB_MITEMS; i++)
    {
      play.mitem[i].active = mem_getc(f);
      mem_read(play.mitem[i].name, 11, 1, f);
      /* The item script could overflow, overwriting 'seq'; if */
      play.mitem[i].name[11-1] = '\0'; // safety
      play.mitem[i].seq = (int)mem_get(4, f);
      play.mitem[i].frame = (int)mem_get(4, f);
    }
  // skip first originally unused item entry
  mem_read(skipbuf, 20, 1, f);
  for (i = 0; i < NB_ITEMS; i++)
    {
      play.item[i].active = mem_getc(f);
      mem_read(play.item[i].name, 11, 1, f);
      play.item[i].name[11-1] = '\0'; // safety
      play.item[i].seq = (int)mem_get(4, f);
      play.item[i].frame = (int)mem_get(4, f);
    }
  // offset 784

  play.curitem = (int)mem_get(4, f) - 1;
  mem_read(skipbuf, 4, 1, f); // reproduce unused 'unused' field
  mem_read(skipbuf, 4, 1, f); // reproduce unused 'counter' field
  mem_read(skipbuf, 1, 1, f); // reproduce unused 'idle' field
  mem_read(skipbuf, 3, 1, f); // reproduce memory alignment
  // offset 796

  for (i = 0; i < 769; i++)
    {
      /* Thoses are char arrays, not null-terminated strings */
      int j = 0;
      mem_read(play.spmap[i].type, 100, 1, f);
      for (j = 0; j < 100; j++)
	play.spmap[i].seq[j] = (short)mem_get(2, f);
      mem_read(play.spmap[i].frame, 100, 1, f);
      play.spmap[i].last_time = (unsigned int)mem_get(4, f);
    }

  /* Here's we'll perform a few tricks to respect a misconception in
     the original savegame format */
  // skip first originally unused play.button entry
  mem_read(skipbuf, 4, 1, f);
  // first play.var entry (cf. below) was overwritten by
  // play.button[10], writing 10 play.button entries:
  for (i = 0; i < 10; i++) // use fixed 10 rather than NB_BUTTONS
    input_set_button_action(i, (int)mem_get(4, f));
#ifdef FREEDINK_HD_INTERFACE
  hd_controller_apply();
#endif
  // skip the rest of first unused play.var entry
  mem_read(skipbuf, 32-4, 1, f);

  // reading the rest of play.var
  for (i = 1; i < MAX_VARS; i++)
    {
      play.var[i].var = (int)mem_get(4, f);
      mem_read(play.var[i].name, 20, 1, f);
      play.var[i].name[20-1] = '\0'; // safety
      play.var[i].scope = (int)mem_get(4, f);
      play.var[i].active = mem_getc(f);
      mem_read(skipbuf, 3, 1, f); // reproduce memory alignment
    }

  play.push_active = mem_getc(f);
  mem_read(skipbuf, 3, 1, f); // reproduce memory alignment
  play.push_dir = (int)mem_get(4, f);

  play.push_timer = (int)mem_get(4, f);

  play.last_talk = (int)mem_get(4, f);
  play.mouse = (int)mem_get(4, f);
  play.item_type = (enum item_type)mem_getc(f);
  mem_read(skipbuf, 3, 1, f); // reproduce memory alignment
  play.last_map = (int)mem_get(4, f);
  mem_read(skipbuf, 4, 1, f); // reproduce unused 'crap' field
  mem_read(skipbuf, 95 * 4, 1, f); // reproduce unused 'buff' field
  mem_read(skipbuf, 20 * 4, 1, f); // reproduce unused 'dbuff' field
  mem_read(skipbuf, 10 * 4, 1, f); // reproduce unused 'lbuff' field
  
  /* v1.08: use wasted space for storing file location of map.dat,
     dink.dat, palette, and tiles */
  /* char cbuff[6000]; */
  /* Thoses are char arrays, not null-terminated strings */
  mem_read(mapdat, 50, 1, f);
  mem_read(dinkdat, 50, 1, f);
  mem_read(play.palette, 50, 1, f);

  for (i = 0; i < GFX_TILES_NB_SETS+1; i++)
    {
      mem_read(play.tile[i].file, 50, 1, f);
      play.tile[i].file[50-1] = '\0'; // safety
    }
  for (i = 0; i < 100; i++)
    {
      mem_read(play.func[i].file, 10, 1, f);
      play.func[i].file[10-1] = '\0'; // safety
      mem_read(play.func[i].func, 20, 1, f);
      play.func[i].func[20-1] = '\0'; // safety
    }
  /* Remains 750 unused chars at the end of the file. */
#ifdef FREEDINK_HD_INTERFACE
  char saved_music[241] = {};
  bool saved_music_known = false;
  if (hd_music_save_enabled())
    {
      char record[750] = {};
      if (save_limit - save_pos >= sizeof(record) &&
          mem_read(record, 1, sizeof(record), f) == sizeof(record) &&
          !memcmp(record, hd_music_magic, sizeof(hd_music_magic)) &&
          memchr(record + 8, 0, sizeof(saved_music)))
        {
          memcpy(saved_music, record + 8, sizeof(saved_music));
          saved_music_known = !strchr(saved_music, '/') &&
              !strchr(saved_music, 92) && !strstr(saved_music, "..");
        }
    }
#endif

  if (save_bad) return 0;


  if (dversion >= 108)
    {
      // new map, if exist
      if (strlen (mapdat) > 0 && strlen (dinkdat) > 0)
	{
	  g_dmod.map = EditorMap(dinkdat, mapdat);
	  g_dmod.map.load();
	}
      
      // load palette
      if (strlen(play.palette) > 0)
	{
	  if (gfx_palette_set_from_bmp(play.palette) < 0)
	    log_error("Couldn't load palette from '%s': %s", play.palette, SDL_GetError());
	  gfx_palette_get_phys(GFX_ref_pal);
	}
      
      /* Reload tiles */
      g_dmod.bgTilesets.loadDefault();
      
      /* Replace with custom tiles if needed */
      for (i = 1; i <= GFX_TILES_NB_SETS; i++)
	if (strlen(play.tile[i].file) > 0)
	  g_dmod.bgTilesets.loadSlot(i, play.tile[i].file);
    }
  
  
  spr[1].damage = 0;
  walk_off_screen = 0;
  spr[1].nodraw = 0;
  push_active = 1;
  
  time(&time_start);
  
  int script = load_script("main", 0);
  locate(script, "main");
  run_script(script);
  //lets attach our vars to the scripts
  
  attach();
  log_debug("Attached vars.");
  dinkspeed = 3;
  
  if (*pcur_weapon >= 1 && *pcur_weapon <= NB_ITEMS)
    {
      if (play.item[*pcur_weapon - 1].active == 0)
	{
	  *pcur_weapon = 1;
	  weapon_script = 0;
	  log_error("Loadgame error: Player doesn't have armed weapon - changed to 1.");
	}
      else
	{
	  weapon_script = load_script(play.item[*pcur_weapon - 1].name, 1000);
	  if (locate(weapon_script, "DISARM"))
	    run_script(weapon_script);
	  weapon_script = load_script(play.item[*pcur_weapon - 1].name, 1000);
	  if (locate(weapon_script, "ARM"))
	    run_script(weapon_script);
	}
    }
  if (*pcur_magic >= 1 && *pcur_magic <= NB_MITEMS)
    {
      if (play.item[*pcur_magic - 1].active == /*false*/0)
	{
	  *pcur_magic = 0;
	  magic_script = 0;
	  log_error("Loadgame error: Player doesn't have armed magic - changed to 0.");
	}
      else
	{
	  
	  magic_script = load_script(play.mitem[*pcur_magic - 1].name, 1000);
	  if (locate(magic_script, "DISARM"))
	    run_script(magic_script);
	  magic_script = load_script(play.mitem[*pcur_magic - 1].name, 1000);
	  if (locate(magic_script, "ARM"))
	    run_script(magic_script);
	}
    }
  kill_repeat_sounds_all();
  game_load_screen(g_dmod.map.loc[*pplayer_map]);
  log_info("Loaded map.");
  draw_screen_game();
  log_info("Map drawn.");
#ifdef FREEDINK_HD_INTERFACE
  // Restore only inherited music; explicit map and script music wins.
  if (hd_music_save_enabled() && *pplayer_map >= 1 && *pplayer_map <= 768)
    {
      log_info("HD music restore: map=%d track=%d last_map=%d known=%d playing=%d",
          *pplayer_map, g_dmod.map.music[*pplayer_map], play.last_map,
          saved_music_known, something_playing());
      if (saved_music_known && saved_music[0] && midi_active &&
          !something_playing() && g_dmod.map.music[*pplayer_map] == 0)
        PlayMidi(saved_music);
    }
#endif
  
  last_saved_game = num;
  
  return /*true*/1;
}


void save_game(int num)
{
  char skipbuf[10000]; // more than any fseek we do
  memset(skipbuf, 0, 10000);

  FILE *f;

  //lets set some vars first
  time_t ct;
  time(&ct);
  play.minutes += (int) (difftime(ct,time_start) / 60);
        //reset timer
  time(&time_start);

  f = NULL; save_pos=0; save_bad=false;
  /* Portably dump struct player_info play to disk */
  int i = 0;
  mem_num(dversion, 4, f);
  // set_save_game_info() support:
  {
    char* info_temp = strdup(save_game_info);
    decipher_string(&info_temp, 0);
    // The original read 78 bytes from a shorter string.
    char info[77+1] = {};
    strncpy(info, info_temp, 77);
    mem_write(info, 77+1, 1, f);
    free(info_temp);
  }
  mem_write(skipbuf, 118, 1, f); // unused
  // offset 200
  mem_num(play.minutes, 4, f);
  mem_num(spr[1].x, 4, f);
  mem_num(spr[1].y, 4, f);
  mem_write(skipbuf, 4, 1, f); // unused 'die' field
  mem_num(spr[1].size, 4, f);
  mem_num(spr[1].defense, 4, f);
  mem_num(spr[1].dir, 4, f);
  mem_num(spr[1].pframe, 4, f);
  mem_num(spr[1].pseq, 4, f);
  mem_num(spr[1].seq, 4, f);
  mem_num(spr[1].frame, 4, f);
  mem_num(spr[1].strength, 4, f);
  mem_num(spr[1].base_walk, 4, f);
  mem_num(spr[1].base_idle, 4, f);
  mem_num(spr[1].base_hit, 4, f);
  mem_num(spr[1].que, 4, f);
  // offset 264

  // skip first originally unused mitem entry
  mem_write(skipbuf, 20, 1, f);
  for (i = 0; i < NB_MITEMS; i++)
    {
      mem_putc(play.mitem[i].active, f);
      mem_write(play.mitem[i].name, 11, 1, f);
      mem_num(play.mitem[i].seq, 4, f);
      mem_num(play.mitem[i].frame, 4, f);
    }
  // skip first originally unused item entry
  mem_write(skipbuf, 20, 1, f);
  for (i = 0; i < NB_ITEMS; i++)
    {
      mem_putc(play.item[i].active, f);
      mem_write(play.item[i].name, 11, 1, f);
      mem_num(play.item[i].seq, 4, f);
      mem_num(play.item[i].frame, 4, f);
    }
  // offset 784

  mem_num(play.curitem + 1, 4, f);
  mem_write(skipbuf, 4, 1, f); // reproduce unused 'unused' field
  mem_write(skipbuf, 4, 1, f); // reproduce unused 'counter' field
  mem_write(skipbuf, 1, 1, f); // reproduce unused 'idle' field
  mem_write(skipbuf, 3, 1, f); // reproduce memory alignment
  // offset 796

  for (i = 0; i < 769; i++)
    {
      int j = 0;
      mem_write(play.spmap[i].type, 100, 1, f);
      for (j = 0; j < 100; j++)
	mem_num(play.spmap[i].seq[j], 2, f);
      mem_write(play.spmap[i].frame, 100, 1, f);
      mem_num(play.spmap[i].last_time, 4, f);
    }

  /* Here's we'll perform a few tricks to respect a misconception in
     the original savegame format */
  // skip first originally unused play.button entry
  mem_write(skipbuf, 4, 1, f);
  // first play.var entry (cf. below) was overwritten by
  // play.button[10], writing 10 play.button entries:
  for (i = 0; i < 10; i++) // use fixed 10 rather than NB_BUTTONS
    mem_num(input_get_button_action(i), 4, f);
  // skip the rest of first unused play.var entry
  mem_write(skipbuf, 32-4, 1, f);

  // writing the rest of play.var
  cheats().before_save(*pgold);
  for (i = 1; i < MAX_VARS; i++)
    {
      mem_num(play.var[i].var, 4, f);
      mem_write(play.var[i].name, 20, 1, f);
      mem_num(play.var[i].scope, 4, f);
      mem_putc(play.var[i].active, f);
      mem_write(skipbuf, 3, 1, f); // reproduce memory alignment
    }
  cheats().after_save(*pgold);

  mem_putc(play.push_active, f);
  mem_write(skipbuf, 3, 1, f); // reproduce memory alignment
  mem_num(play.push_dir, 4, f);

  mem_num(play.push_timer, 4, f);

  mem_num(play.last_talk, 4, f);
  mem_num(play.mouse, 4, f);
  mem_putc(play.item_type, f);
  mem_write(skipbuf, 3, 1, f); // reproduce memory alignment
  mem_num(play.last_map, 4, f);
  mem_write(skipbuf, 4, 1, f); // reproduce unused 'crap' field
  mem_write(skipbuf, 95 * 4, 1, f); // reproduce unused 'buff' field
  mem_write(skipbuf, 20 * 4, 1, f); // reproduce unused 'dbuff' field
  mem_write(skipbuf, 10 * 4, 1, f); // reproduce unused 'lbuff' field
  
  /* v1.08: use wasted space for storing file location of map.dat,
     dink.dat, palette, and tiles */
  /* char cbuff[6000];*/
  { char v[50]={}; strncpy(v,g_dmod.map.map_dat.c_str(),49); mem_write(v,50,1,f); }
  { char v[50]={}; strncpy(v,g_dmod.map.dink_dat.c_str(),49); mem_write(v,50,1,f); }
  mem_write(play.palette, 50, 1, f);

  for (i = 0; i < GFX_TILES_NB_SETS+1; i++)
    mem_write(play.tile[i].file, 50, 1, f);
  for (i = 0; i < 100; i++)
    {
      mem_write(play.func[i].file, 10, 1, f);
      mem_write(play.func[i].func, 20, 1, f);
    }
#ifdef FREEDINK_HD_INTERFACE
  if (hd_music_save_enabled())
    {
      char record[750] = {};
      memcpy(record, hd_music_magic, sizeof(hd_music_magic));
      snprintf(record + 8, 241, "%s", hd_current_music());
      mem_write(record, sizeof(record), 1, f);
    }
  else
#endif
    mem_write(skipbuf, 750, 1, f);

  if (store_buffer(num)) last_saved_game=num;
  else log_error("PS5 save failed slot=%d",num);
}
