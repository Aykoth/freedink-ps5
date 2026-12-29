/**
 * Game choice interface for DinkC

 * Copyright (C) 1997, 1998, 1999, 2002, 2003  Seth A. Robinson
 * Copyright (C) 2005, 2007, 2008, 2009, 2010, 2012, 2014, 2015  Sylvain Beucler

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

#include "game_choice.h"
#include "SDL.h"
#include "log.h"
#include "game_engine.h" /* play */
#include "gfx_fonts.h"
#include "input.h"
#include "sfx.h"

#ifdef FREEDINK_HD_INTERFACE
#include "paths.h"
#include "dinkc.h"
#include "hd_controller.h"
#include "live_sprites_manager.h"
#endif

struct game_choice_struct game_choice;

void game_choice_start(int script, int nb_choices) {
  game_choice.last = nb_choices;
  game_choice.cur = 1;
  game_choice.active = /*true*/1;
  game_choice.page = 1;
  game_choice.cur_view = 1;
  game_choice.script = script;

#ifndef FREEDINK_PS5
  int ret = SDL_SetRelativeMouseMode(SDL_TRUE);
  if (ret == -1)
    log_error("Relative mouse positionning not supported on this platform.");
#endif
  // TODO INPUT: relative mode is messed with pen tablets
}

void game_choice_stop() {
  game_choice.active = /*false*/0;
#ifndef FREEDINK_PS5
  SDL_SetRelativeMouseMode(SDL_FALSE);
#endif
  // Avoid spurious mouse events in case when we set relative mouse
  // mode back and forth in a single frame during talk_stop/talk_start
  // (aka text submenu):
  SDL_PumpEvents();
}

void game_choice_clear()
{
  memset(&game_choice, 0, sizeof(game_choice));
  play.mouse = 0;
}

void game_choice_logic() {
	if (!game_choice.active)
		return;

#ifdef FREEDINK_HD_INTERFACE
    // Circle goes back, in known lists only. Add-ons without a pause script of their own use the campaign's; lists
    // are recognised by their words, so other scripts are left alone.
    if(hd_circle_pressed &&
       game_choice.script>0 && game_choice.script<MAX_SCRIPTS &&
       rinfo[game_choice.script] && rinfo[game_choice.script]->name &&
       !game_choice.buffer[0]) {
        const bool pause=!SDL_strcasecmp(rinfo[game_choice.script]->name,"escape");
        const auto is=[](int i,const char *words){return !SDL_strcasecmp(game_choice.line[i],words) && game_choice.line_return[i]==i;};
        int cancel=0;
        // Any list of saved games, to load or to save, and the save machine's first question.
        if(game_choice.last==11 && is(11,"Nevermind") && !SDL_strncmp(game_choice.line[1],"Slot ",5)) cancel=11;
        else if(game_choice.last==2 && is(1,"Save your game") && is(2,"Leave the strange machine")) cancel=2;
        else if(pause && game_choice.last==6 && is(5,"Continue")) cancel=5;
        else if(pause && game_choice.last==2 && is(2,"No, go back!")) cancel=2;
        else if(pause && game_choice.last==2 && is(2,"I was just kidding, back to the action, please")) {
            // The script itself can only return to the game from here: open the pause menu again.
            hd_circle_pressed=hd_cross_pressed=false; hd_circle_used=true;
            const int old=game_choice.script;
            game_choice_stop();
            kill_script(old);
            const int again=load_script("escape",1000);
            if(again && locate(again,(char*)"MAIN")) run_script(again);
            else spr[1].freeze=0;
            return;
        }
        if(cancel) {
            hd_circle_pressed=false; hd_circle_used=true;
            hd_cross_pressed=false;
            sjoy.button[ACTION_ATTACK]=0;
            int script=game_choice.script;
            game_choice_stop();
            *presult=game_choice.line_return[cancel];
            SoundPlayEffect(17,22050,0,0,0);
            run_script(script);
            return;
        }
    }
#endif
	int talk_hold = game_choice.cur;
#ifdef FREEDINK_PS5
    static Uint32 next = 0;
    static int previous = 0;
    int direction = (sjoy.down || sjoy.right) - (sjoy.up || sjoy.left);
    Uint32 now = SDL_GetTicks();
    if (direction && (direction != previous || (Sint32)(now-next) >= 0)) {
        game_choice.cur += direction;
        next = now + (direction != previous ? 350 : 180);
    }
    previous = direction;
    play.mouse = 0;
#else
	if (sjoy.rightd)
		game_choice.cur++;
	if (sjoy.downd)
		game_choice.cur++;
	if (sjoy.upd)
		game_choice.cur--;
	if (sjoy.leftd)
		game_choice.cur--;

	if (play.mouse > 20) {
		game_choice.cur++;
		play.mouse = 0;
	}
	
	if (play.mouse < -20) {
		game_choice.cur--;
		play.mouse = 0;
	}

#endif

 begin:
	// TODO: move out view logic to renderer
	int sx = 184;
	int x_depth = 335;
	game_choice.choices_y = 94;

	int sy_hold, y_hold = 0;
	if (game_choice.newy != -5000)
		game_choice.choices_y = game_choice.newy;

	sy_hold = game_choice.choices_y;


	if (talk_hold != game_choice.cur) {
		if (game_choice.cur >= game_choice.cur_view)
			if (game_choice.cur <= game_choice.cur_view_end)
				SoundPlayEffect(11, 22050,0,0,0);
	}
	
	//tabulate distance needed by text, LORDII experience helped here
	{
		int i = game_choice.cur_view;
		for (; i < game_choice.last; i++) {
			rect rcRect;
			rect_set(&rcRect, sx,y_hold, 463,x_depth+100);
			/* Don't print, only check the height in pixel: */
			y_hold = print_text_wrap(game_choice.line[i], &rcRect, 1,
									 1, FONT_DIALOG);
			sy_hold += y_hold;
			
			if (sy_hold > x_depth) {
				game_choice.cur_view_end = i-1;
				goto death;
			}
		}
		
		game_choice.cur_view_end = i;
	}

	if (game_choice.cur_view == 1 && game_choice.cur_view_end == game_choice.last) {
		// Small enough to fit on one screen, lets center it!
		game_choice.choices_y += ((x_depth - sy_hold) / 2) - 20;
	}
	
 death:
	if (game_choice.cur > game_choice.last) {
		SoundPlayEffect(11, 22050,0,0,0);
		game_choice.cur = 1;
	}
	if (game_choice.cur < 1) {
		SoundPlayEffect(11, 22050,0,0,0);
		game_choice.cur = game_choice.last;
	}

	if (game_choice.cur > game_choice.cur_view_end) {
		game_choice.cur_view = game_choice.cur;
		game_choice.page++;
		goto begin;
	}
	if (game_choice.cur < game_choice.cur_view) {
		game_choice.cur_view = 1;
		game_choice.page--;
		goto begin;
	}


	// Prepare arrow animation
	if (game_choice.timer < thisTickCount) {
		game_choice.curf++;
		game_choice.timer = thisTickCount+100;
	}
	if (game_choice.curf == 0) game_choice.curf = 1;
	if (game_choice.curf > 7) game_choice.curf = 1;

	// Return to script on choice
#ifdef FREEDINK_HD_INTERFACE
    const bool confirm=hd_base_campaign()?hd_cross_pressed:bool(sjoy.button[ACTION_ATTACK]);
#else
    const bool confirm=sjoy.button[ACTION_ATTACK];
#endif
    if (confirm || mouse1) {
#ifdef FREEDINK_HD_INTERFACE
        if(hd_base_campaign()) {
            hd_cross_pressed=false;
            sjoy.button[ACTION_ATTACK]=0;
        }
#endif
		mouse1 = /*false*/0;
		game_choice_stop();
		*presult = game_choice.line_return[game_choice.cur];
		SoundPlayEffect(17, 22050,0,0,0);
		
		if (game_choice.script != 0) {
			//we need to continue a script
			run_script(game_choice.script);
		}
	}
}
