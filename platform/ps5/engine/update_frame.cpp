/**
 * FreeDink (not FreeDinkEdit) screen update

 * Copyright (C) 1997, 1998, 1999, 2002, 2003  Seth A. Robinson
 * Copyright (C) 2005, 2006  Dan Walma
 * Copyright (C) 2005, 2007, 2008, 2009, 2010, 2011, 2012, 2014, 2015  Sylvain Beucler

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

#include "update_frame.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
/* #include <windows.h> */
/* #include <ddraw.h> */
#include "SDL.h"
#include "SDL2_framerate.h"

#include "game_engine.h"
#include "live_sprites_manager.h"
#include "DMod.h"
#include "editor_screen.h"
#include "live_screen.h"
#include "live_sprite.h"
#include "freedink.h"
#include "brains.h"
#include "gfx.h"
#include "gfx_sprites.h"
#include "gfx_tiles.h"
#include "dinkini.h"
#include "bgm.h"
#include "log.h"
#include "rect.h"
#include "input.h"
extern void input_follow_pad(void);
#include "sfx.h"
#include "text.h"
#include "game_choice.h"
#include "game_choice_renderer.h"
#ifdef FREEDINK_HD_INTERFACE
#include "hd_title.h"
#include "hd_pause.h"
#include "quick_save.h"
#include "wide.h"
#include "hd_controller.h"
#include "ps5_menu_pointer.h"
#include "brain.h"
#include "paths.h"
#include "dinkc.h"
#include "SDL_mixer.h"
extern void game_pause_clock(bool);
static bool hd_game_paused = false;
bool hd_pause_on() { return hd_game_paused; }
static bool hd_music_paused = false;
static unsigned hd_paused_channels = 0;
static bool hd_pause_choice() {
    const auto &c = game_choice;
    return c.active && c.script > 0 && c.script < MAX_SCRIPTS &&
        rinfo[c.script] && rinfo[c.script]->name &&
        !SDL_strcasecmp(rinfo[c.script]->name, "escape");
}
static void hd_pause_set(bool now) {
    if (now == hd_game_paused) return;
    extern void hd_interface_sound(int);
    game_pause_clock(now);
    if (now) {
        hd_music_paused = Mix_PlayingMusic() && !Mix_PausedMusic();
        if (hd_music_paused) Mix_PauseMusic();
        hd_paused_channels = 0;
        for (int i=0; i<20; ++i) if (Mix_Playing(i) && !Mix_Paused(i)) {
            Mix_Pause(i); hd_paused_channels |= 1u << i;
        }
    } else {
        if (hd_music_paused) Mix_ResumeMusic();
        for (int i=0; i<20; ++i) if (hd_paused_channels & (1u << i)) Mix_Resume(i);
        hd_paused_channels = 0; hd_music_paused = false;
    }
    hd_game_paused = now;
    log_info("HD gameplay pause: %s (mode=%d)", now ? "entered" : "left", mode);
    hd_interface_sound(now ? 1 : 2);
}
#include "IOGfxSurfaceSW.h"
#endif
#include "status.h"

/* For printing strings in process_talk */
#include "gfx_fonts.h"

static unsigned long mold;

/* Fills 'struct seth_joy sjoy' with the current keyboard and/or
   joystick state */
/* TODO INPUT: group all input checks here, and switch to events
   processing rather than keystate parsing for 'justpressed' events
   (to avoid having to maintain a fake keyboard state in input.c) */
#ifdef FREEDINK_HD_INTERFACE
bool hd_cross_pressed=false;
bool hd_circle_pressed=false;
bool hd_circle_used=false;
bool hd_options_pressed=false;
bool hd_any_button_pressed=false;
uint32_t hd_physical_held=0;
uint32_t hd_physical_pressed=0;
static bool hd_keyboard_confirm_held=false;
static Uint32 menu_used=0;
static bool menu_was_open=false;
#endif
void check_joystick()
{
#ifdef FREEDINK_HD_INTERFACE
  Uint32 raw=0;
#endif
  /* Clean-up */
  /* Actions */
  {
    int a = ACTION_FIRST;
    for (a = ACTION_FIRST; a < ACTION_LAST; a++)
      sjoy.joybit[a] = 0;
  }
  
  /* Arrows */
  sjoy.right = 0;
  sjoy.left = 0;
  sjoy.up = 0;
  sjoy.down = 0;

  /* Arrows triggered (not maintained pressed) */
  sjoy.rightd = 0;
  sjoy.leftd = 0;
  sjoy.upd = 0;
  sjoy.downd = 0;
	
  if (joystick)
    {
      SDL_JoystickUpdate(); // required even with joystick events enabled
      input_follow_pad();
      Sint16 x_pos = 0, y_pos = 0;
      /* SDL counts buttons from 0, not from 1 */
      int i = 0;
      const int num_buttons = SDL_JoystickNumButtons(jinfo);
#ifdef FREEDINK_HD_INTERFACE
      // Poll physical button edges before applying any gameplay mapping.
      for(int b=0;b<num_buttons && b<32;++b)
          if(SDL_JoystickGetButton(jinfo,b)) raw|=Uint32(1)<<b;
      if(!(raw & (1u<<1))) hd_circle_used=false;
      // The game acts on held buttons (magic): one that closed a map, a list or the inventory does nothing until released.
      const bool menu=showb.active || game_choice.active || show_inventory || hd_game_paused;
      if(menu_was_open && !menu) menu_used|=hd_physical_held;
      menu_used&=raw; menu_was_open=menu;
#endif
      for (i = 0; i < NB_BUTTONS && i < num_buttons; i++) {
        if (!SDL_JoystickGetButton(jinfo, i))
          continue;
#ifdef FREEDINK_HD_INTERFACE
        if ((i == 1 && hd_circle_used) || (menu_used >> i & 1)) continue;
#endif
        int action = input_get_button_action(i);
        // L3, R3 and L1 as button 8 to 10: quick save, quick load and quest_keys.h look after them.
        if (i >= 7 && action >= ACTION_BUTTON7 && action <= ACTION_BUTTON10 && !wait4b.active) continue;
        // Older PS5 saves stored NOOP for the touchpad. Treat that
        // legacy value as Map at runtime, but respect explicit remaps.
        if (i == 4 && action == ACTION_NOOP)
          action = ACTION_MAP;
        if (action>=ACTION_FIRST && action<ACTION_LAST) sjoy.joybit[action] = 1;
      }

      if (SDL_JoystickGetButton(jinfo, 11)) sjoy.up = 1;
      if (SDL_JoystickGetButton(jinfo, 12)) sjoy.down = 1;
      if (SDL_JoystickGetButton(jinfo, 13)) sjoy.left = 1;
      if (SDL_JoystickGetButton(jinfo, 14)) sjoy.right = 1;
      x_pos = SDL_JoystickGetAxis(jinfo, 0);
      y_pos = SDL_JoystickGetAxis(jinfo, 1);
      /* Using thresold=10% (original game) is just enough to get rid
	 of the noise. Let's use 30% instead, otherwise Dink will go
	 diags too easily. */
      {
	Sint16 threshold = 32767 * 30/100;
	if (x_pos < -threshold) sjoy.left  = 1;
	if (x_pos > +threshold) sjoy.right = 1;
	if (y_pos < -threshold) sjoy.up    = 1;
	if (y_pos > +threshold) sjoy.down  = 1;
      }
    }
  
#ifdef FREEDINK_HD_INTERFACE
  const Uint32 pressed=raw & ~hd_physical_held;
  hd_physical_pressed=pressed;
  const bool keyboard_confirm=input_getscancodestate(SDL_SCANCODE_LCTRL) || input_getscancodestate(SDL_SCANCODE_RCTRL);
  hd_cross_pressed=(pressed & 1u) || (keyboard_confirm && !hd_keyboard_confirm_held);
  hd_circle_pressed=(pressed & (1u<<1))!=0;
  hd_options_pressed=(pressed & (1u<<6))!=0;
  hd_any_button_pressed=pressed!=0;
  hd_keyboard_confirm_held=keyboard_confirm;
  hd_physical_held=raw;
#endif
  if (input_getscancodestate(SDL_SCANCODE_LCTRL) || input_getscancodestate(SDL_SCANCODE_RCTRL)) sjoy.joybit[ACTION_ATTACK] = 1;
  if (input_getscancodestate(SDL_SCANCODE_SPACE)) sjoy.joybit[ACTION_TALK] = 1;
  if (input_getscancodestate(SDL_SCANCODE_LSHIFT) || input_getscancodestate(SDL_SCANCODE_RSHIFT)) sjoy.joybit[ACTION_MAGIC] = 1;
  if (input_getscancodestate(SDL_SCANCODE_RETURN)) sjoy.joybit[ACTION_INVENTORY] = 1;
  if (input_getscancodestate(SDL_SCANCODE_ESCAPE)) sjoy.joybit[ACTION_MENU] = 1;
  if (input_getscancodestate(SDL_SCANCODE_6)) sjoy.joybit[ACTION_MAP] = 1;
  if (input_getcharstate(SDLK_m)) sjoy.joybit[ACTION_MAP] = 1;
  if (input_getscancodestate(SDL_SCANCODE_7)) sjoy.joybit[ACTION_BUTTON7] = 1;
  
  {
    int a = ACTION_FIRST;
    for (a = ACTION_FIRST; a < ACTION_LAST; a++)
      {
	sjoy.button[a] = 0;
	if (sjoy.joybit[a] && sjoy.joybitold[a] == 0)
	  /* Button was just pressed */
	  sjoy.button[a] = 1;
	sjoy.joybitold[a] = sjoy.joybit[a];
      }
  }
  
  if (input_getscancodestate(SDL_SCANCODE_RIGHT) || sjoy.joybit[ACTION_RIGHT]) sjoy.right = 1;
  if (input_getscancodestate(SDL_SCANCODE_LEFT)  || sjoy.joybit[ACTION_LEFT])  sjoy.left  = 1;
  if (input_getscancodestate(SDL_SCANCODE_DOWN)  || sjoy.joybit[ACTION_DOWN])  sjoy.down  = 1;
  if (input_getscancodestate(SDL_SCANCODE_UP)    || sjoy.joybit[ACTION_UP])    sjoy.up    = 1;
  
  if (sjoy.right && sjoy.rightold == 0)
    sjoy.rightd = 1;
  sjoy.rightold = sjoy.right;
	
  if (sjoy.left && sjoy.leftold == 0)
    sjoy.leftd = 1;
  sjoy.leftold = sjoy.left;
  
  if (sjoy.up && sjoy.upold == 0)
    sjoy.upd = 1;
  sjoy.upold = sjoy.up;
	
  if (sjoy.down && sjoy.downold == 0)
    sjoy.downd = 1;
  sjoy.downold = sjoy.down;

  
  /* High speed */
  if (input_getscancodestate(SDL_SCANCODE_TAB) == 1)
    {
      game_set_high_speed();
    }
  else if (input_getscancodestate(SDL_SCANCODE_TAB) == 0)
    {
      game_set_normal_speed();
    }
  

  if (wait4b.active)
    {
      //check for dirs
      
      if (sjoy.rightd) wait4b.button = 16;
      if (sjoy.leftd)  wait4b.button = 14;
      if (sjoy.upd)    wait4b.button = 18;
      if (sjoy.downd)  wait4b.button = 12;
      
      sjoy.rightd = 0;
      sjoy.downd = 0;
      sjoy.upd = 0;
      sjoy.leftd = 0;
      
      //check buttons
      {
	int a = ACTION_FIRST;
	for (a = ACTION_FIRST; a < ACTION_LAST; a++)
	  {
	    if (sjoy.button[a])
	      //button was pressed
	      wait4b.button = a;
	    sjoy.button[a] = /*false*/0;
	  }
      }
      
      if (wait4b.button != 0)
	{
	  *presult = wait4b.button;
	  wait4b.active = /*false*/0;
	  run_script(wait4b.script);
	}
    }
}

#ifdef FREEDINK_ACCELERATED
#define FD_TOUCH(s) (s)->touch()
#define FD_TOUCH_MENU(s) (s)->touchMenu()
#else
#define FD_TOUCH(s) ((void)0)
#define FD_TOUCH_MENU(s) ((void)0)
#endif
#ifdef FREEDINK_HD_INTERFACE
// The scene behind the pause menu and the lists opened from it, in both resolutions.
static IOGfxSurfaceSW *pause_scene = nullptr;
static void pause_scene_drop() { delete pause_scene; pause_scene = nullptr; }
static void pause_scene_keep(IOGfxSurfaceSW *from) {
    pause_scene_drop();
    SDL_Surface *copy = SDL_ConvertSurface(from->image, from->image->format, 0);
    if (!copy) return;
    pause_scene = new IOGfxSurfaceSW(copy);
#ifdef FREEDINK_ACCELERATED
    pause_scene->buffer = true;
#endif
    pause_scene->blit(from, nullptr, nullptr);
}
#endif
void updateFrame() {
	check_joystick();
#ifdef FREEDINK_HD_INTERFACE
    quick_tick();
    wide_tick();
    auto *pause_target = dynamic_cast<IOGfxSurfaceSW *>(IOGFX_backbuffer);
    if (hd_pause_choice()) {
        if (!hd_game_paused && pause_target && !pause_scene) {
            hd_pause_opened();    // the script waited before its list
            pause_scene_keep(pause_target);
        }
        hd_pause_set(true);
        abort_this_flip = 0;
        if (pause_scene && pause_target) pause_target->blit(pause_scene, nullptr, nullptr);
        if (!hd_pause_audio_input(pause_target ? pause_target->image : nullptr, SDL_GetTicks()))
            game_choice_logic();
        if (hd_pause_choice()) game_choice_renderer_render();
        else { hd_pause_audio_reset(); hd_pause_set(false); pause_scene_drop(); }
        return;
    }
    if (hd_game_paused) { hd_pause_audio_reset(); hd_pause_set(false); }
    pause_scene_drop();
#endif
	
	int move_result ;
    
	int max_s;
	int rank[MAX_SPRITES_AT_ONCE];
	
	abort_this_flip = /*false*/0;
	
	
	/* This run prepares a screen transition (when Dink runs to the border) */
	bool get_frame = false;
	
	/* Screen transition preparation start point */
 trigger_start:
	
	game_compute_speed();

	if (showb.active) {
		process_show_bmp();
		return;
	}

	// Things to do every 1/10th second
	if (thisTickCount > mold+100) {
		mold = thisTickCount;
		
		if (bow.active) bow.hitme = /*true*/1;
		
		if (*pupdate_status == 1) update_status_all();
		
		update_sound();
		
		process_animated_tiles(g_dmod.bgTilesets.slots, cur_ed_screen.t, thisTickCount);
	}
	
	if (show_inventory) {
		process_item();
		return;
	}
	
	if (transition_in_progress) {
#ifdef FREEDINK_HD_INTERFACE
		if (wide_waiting()) { abort_this_flip = 1; return; }
#endif
		transition(fps_final);
		return;
	}
	
	
	/* Fade to black, etc. */
	if (process_upcycle) up_cycle();
	if (process_warp > 0) process_warp_man();
	if (process_downcycle) CyclePalette();
	
	
	max_s = last_sprite_created;
	screen_rank_game_sprites(rank);
	
	//Blit from background, which holds the base scene.
	IOGFX_backbuffer->blit(IOGFX_background, NULL, NULL);
#ifdef FREEDINK_HD_INTERFACE
	wide_compose(get_frame);
#endif
	
	
	if (stop_entire_game == 1) {
		if (game_choice.active) {
			game_choice_logic();
#ifdef FREEDINK_HD_INTERFACE
            auto *hd_target = dynamic_cast<IOGfxSurfaceSW *>(IOGFX_backbuffer);
            if (hd_target && hd_title_render(hd_target->image)) FD_TOUCH_MENU(hd_target);
#endif
            game_choice_renderer_render();
		} else {
			stop_entire_game = 0;
			
			draw_screen_game_background();
			draw_status_all();
		}
		return;
	}
	

	/* Update all active sprites */
	for (int j = 0; j <= max_s; j++) {
		int h = rank[j];
		
		if (!(h > 0 && spr[h].active && spr[h].disabled == 0))
			continue;
		
		spr[h].moveman = 0; //init thing that keeps track of moving path	
		spr[h].lpx[0] = spr[h].x;
		spr[h].lpy[0] = spr[h].y; //last known legal cords
		
		//inc delay, used by "skip" by all sprites
		spr[h].skiptimer++;
		
		live_sprite_set_kill_start(h, thisTickCount);
		if (live_sprite_is_expired(h, thisTickCount)) {
			lsm_remove_sprite(h);
			get_last_sprite();
			if (spr[h].say_stop_callback > 0)
				run_script(spr[h].say_stop_callback);
		}
		
		if (spr[h].timing > 0) {
			if (thisTickCount > spr[h].wait)
				spr[h].wait = thisTickCount + spr[h].timing;
			else
				goto animate;
		}
		
		if (spr[h].notouch && thisTickCount > spr[h].notouch_timer)
			spr[h].notouch = /*false*/0;

		if (get_frame)
			goto past;

		//brains - predefined bahavior patterns available to any sprite
		if (spr[h].brain == 1) {
			run_through_touch_damage_list(h);
			if (process_warp == 0)
				human_brain(h);
		}
		if (spr[h].brain == 2) bounce_brain(h);
		if (spr[h].brain == 0) no_brain(h);
		if (spr[h].brain == 3) duck_brain(h);
		if (spr[h].brain == 4) pig_brain(h);
		if (spr[h].brain == 5) one_time_brain(h);
		if (spr[h].brain == 6) repeat_brain(h);
		if (spr[h].brain == 7) one_time_brain_for_real(h);
		if (spr[h].brain == 8) text_brain(h);
		if (spr[h].brain == 9) pill_brain(h);
		if (spr[h].brain == 10) dragon_brain(h);
		if (spr[h].brain == 11) missile_brain(h, /*true*/1);
		if (spr[h].brain == 12) scale_brain(h);
		if (spr[h].brain == 13) {
#ifdef FREEDINK_HD_INTERFACE
            if (!hd_title_input(h)) {
                if (h==1 && mode==1 && !game_choice.active) {
                    // A D-Mod retains its custom scripted title and cursor.
                    // Unlike player walking, free menu motion must not depend
                    // on previous direction/mx/my or gameplay hardness.
                    if (!hd_base_campaign() && !spr[h].move_active) {
                        const auto next=ps5_menu_pointer_step(spr[h].x,spr[h].y,spr[h].speed,
                            sjoy.left,sjoy.right,sjoy.up,sjoy.down);
                        if(next.direction)changedir(next.direction,h,spr[h].base_walk);
                        spr[h].x=next.x;spr[h].y=next.y;
                        spr[h].moveman=0;
                        // Reuse the original DinkC click callback path without
                        // running legacy walking movement a second time.
                        const auto left=sjoy.left,right=sjoy.right,up=sjoy.up,down=sjoy.down;
                        sjoy.left=sjoy.right=sjoy.up=sjoy.down=0;
                        sjoy.button[ACTION_ATTACK]=hd_cross_pressed;
                        hd_cross_pressed=false;
                        mouse_brain(h);
                        sjoy.left=left;sjoy.right=right;sjoy.up=up;sjoy.down=down;
                    } else {
                        sjoy.button[ACTION_ATTACK]=hd_cross_pressed;
                        hd_cross_pressed=false;
                        mouse_brain(h);
                    }
                } else mouse_brain(h);
            }
#else
            mouse_brain(h);
#endif
        }
		if (spr[h].brain == 14) button_brain(h);
		if (spr[h].brain == 15) shadow_brain(h);
		if (spr[h].brain == 16) people_brain(h);
		if (spr[h].brain == 17) missile_brain_expire(h);

	animate:
		move_result = check_if_move_is_legal(h);
		
		if (warp_editor_sprite != -500) {
			log_debug("move result is %d", warp_editor_sprite);
			move_result = warp_editor_sprite;
			warp_editor_sprite = -500;
		}
		
		if (spr[h].brain == 1
			&& move_result > 100
			&& cur_ed_screen.sprite[move_result-100].is_warp == 1)
			special_block(move_result - 100);

		{
			bool isHitting = false;
			live_sprite_animate(h, thisTickCount, &isHitting);
			if (isHitting) {
				//this sprite can damage others right now!
				//lets run through the list and tag sprites who were hit with their damage
				run_through_tag_list(h, spr[h].strength);
			}
		}


	past:
		check_seq_status(spr[h].seq);
		draw_sprite_game(IOGFX_backbuffer, h);
#ifdef FREEDINK_HD_INTERFACE
		if (!get_frame) wide_sprite(h);
#endif
	} /* for 0->max_s */
	
	apply_mode();
#ifdef FREEDINK_HD_INTERFACE
    ps5_dmod_ini_music_tick();
#endif

	/* Screen transition? */
	if (spr[1].active && spr[1].brain == 1) {
	  if (did_player_cross_screen()) {
		  /* let's restart and draw the next screen,
	       did_player_cross_screen->grab_trick() screenshot'd the current one
		   and drew base background, just need to place the active sprites */
	    get_frame = true;
	    goto trigger_start;
	  }
	}
	
	/* Screen transition */
	if (get_frame) {
	  get_frame = false;
	  transition_in_progress = 1;
	  SDL_Rect src = { playl, 0, 620 - playl, 400 };
	  IOGFX_tmp2->blit(IOGFX_backbuffer, &src, NULL);
	  abort_this_flip = 1;
	  return;
	}
	
	if (screenlock == 1) {
		//Msg("Drawing screenlock.");
		drawscreenlock();
	}
	
	for (int j = 0; j <= max_s; j++) {
	    int sprite = rank[j];
	    if (sprite > 0 && spr[sprite].active && spr[sprite].brain == 8)
			text_draw(sprite, g_display->brightness);
	}
    
    
	game_choice_logic(); // after brain_keyboard(), otherwise choice triggers Attack
	 #ifdef FREEDINK_HD_INTERFACE
    auto *hd_target = dynamic_cast<IOGfxSurfaceSW *>(IOGFX_backbuffer);
    if (hd_target && hd_title_render(hd_target->image)) FD_TOUCH_MENU(hd_target);
    // The menu just opened: keep the scene without it, or it stays visible behind whatever opens from it.
    if (hd_pause_choice() && hd_target) {
        hd_pause_opened();
        pause_scene_keep(hd_target);
    }
#endif
    game_choice_renderer_render();
	
	kill_scripts_with_inactive_sprites();
	process_callbacks(thisTickCount);
}
