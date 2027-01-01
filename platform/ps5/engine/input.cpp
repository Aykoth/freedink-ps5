/**
 * Keyboard and joystick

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

#include <string.h>

#include "SDL.h"
#include "game_engine.h"
#include "log.h"
#include "input.h"
#ifdef FREEDINK_PSG_RUNTIME
#include "graphics_stats.h"
#endif
#include <stdlib.h>
#include <stdio.h>
#include "gfx.h"
#ifdef FREEDINK_HD_INTERFACE
#include "hd_controller.h"
#endif

/* Input state */
struct seth_joy sjoy;

/* maps joystick buttons to action IDs (attack/attack/map/...). */
/* 10 buttons (indices), 6 different actions + 4 static buttons (values) */
static enum buttons_actions buttons_map[NB_BUTTONS];



/* State of the keyboard, SDL-supported keys */
/* current keyboard state */
Uint8 scancodestate[SDL_NUM_SCANCODES];
/* true if key was just pressed, false if kept pressed or released */
int scancodejustpressed[SDL_NUM_SCANCODES];

/* Mouse left click */
/*bool*/int mouse1 = 0;
  
void input_follow_pad(void);
SDL_Joystick* jinfo;
int joystick = /*true*/1;


/* Access keyboard cached state */
Uint8 input_getscancodestate(SDL_Scancode scancode)
{
  //return SDL_GetKeyboardState(NULL)[scancode];
  return scancodestate[scancode];
}
/*bool*/int input_getscancodejustpressed(SDL_Scancode scancode)
{
  return scancodejustpressed[scancode];
}

/* Mark keys meant to be layout-dependent */
/* Using SDL_Keycode should work, if not let's switch to TextInput */
Uint8 input_getcharstate(SDL_Keycode ch)
{
  //return SDL_GetKeyboardState(NULL)[SDL_GetScancodeFromKey(ch)];
  return scancodestate[SDL_GetScancodeFromKey(ch)];
}
/*bool*/int input_getcharjustpressed(SDL_Keycode ch)
{
  return scancodejustpressed[SDL_GetScancodeFromKey(ch)];
}


void input_init(void)
{
  /* Mouse: keep it within the window and get relative motion events
     ((+x,+y) rather than (x,y)) */

  // Use mouse warping rather than raw input - raw input has a
  // different resolution and acceleration under (at least) X11.
  // It also keeps the mouse within the window in software mode.
  SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_MODE_WARP, "1");

  // TODO: don't attempt to simulate mouse events from touch events -
  // fake mouse events often are de-centered
  SDL_SetHint(SDL_HINT_ANDROID_SEPARATE_MOUSE_AND_TOUCH, "0");

  /* Touch devices */
  {
    int i;
    log_info("Touch devices: %d", SDL_GetNumTouchDevices());
    for (i = 0; i < SDL_GetNumTouchDevices(); i++) {
      SDL_TouchID touchId = SDL_GetTouchDevice(i);
      /* Always '0' on startup I guess: */
      log_info("  Active fingers: %d\n", SDL_GetNumTouchFingers(touchId));
    }
  }

  /* Never show system cursor in our window */
  SDL_ShowCursor(SDL_FALSE);

  /* We'll handle those events manually */
  SDL_EventState(SDL_USEREVENT, SDL_IGNORE);
  SDL_EventState(SDL_SYSWMEVENT, SDL_IGNORE);
  /* Only track button down events */
  SDL_EventState(SDL_MOUSEBUTTONUP, SDL_IGNORE);
  /* We'll enable text inputs on demande (dinkc_console, editor textbox) */
  SDL_EventState(SDL_TEXTINPUT, SDL_IGNORE);
  /* No joystick events unless one is detected */
  SDL_JoystickEventState(SDL_IGNORE);
  /* We use SDL mouse emulation, no touchscreen-specific events */
  // SDL_EventState(SDL_FINGERMOTION, SDL_IGNORE);
  /* We still process through a SDL_PollEvent() loop: */
  /* - SDL_QUIT: quit on window close and Ctrl+C */
  /* - SDL_MOUSEMOTION: required for SDL_SetRelativeMouseMode() */
  /* - SDL_MOUSEBUTTONDOWN: don't miss quick clicks */
  /* - SDL_KEYUP/SDL_KEYDOWN: process by event instead of querying the
       full keyboard state, so we can easily ignore some events
       (e.g. Ctrl+Enter when going fullscreen, Escape when exiting the
       console, etc.) */
  /* - Joystick: apparently we need to keep them, otherwise joystick
       doesn't work at all */

  /* Clear keyboard/joystick buffer */
  memset(&sjoy,0,sizeof(sjoy));
  {
    int a = ACTION_FIRST;
    for (a = ACTION_FIRST; a < ACTION_LAST; a++) 
      sjoy.joybitold[a] = 0;
  }
  sjoy.rightold = 0;
  sjoy.leftold  = 0;
  sjoy.upold    = 0;
  sjoy.downold  = 0;

  /* Define default button->action mapping */
  input_set_default_buttons();
#ifdef FREEDINK_HD_INTERFACE
  hd_controller_load();
#endif

  /* JOY */
  /* Joystick initialization never makes Dink fail for now. */
  /* Note: joystick is originaly only used by the game, not the
     editor. */
  if (joystick == 0)
    return;

  joystick = 0;
  if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) == -1)
    {
      log_error("Error initializing joystick, skipping: %s", SDL_GetError());
      return;
    }

  /* Every signed-in user of the PS5 has a pad of their own. Listen to all
     of them; the one in use becomes 'jinfo' (input_follow_pad). */
  joystick = 1;
  input_follow_pad();
}

/* The pads that are open. 'jinfo' is one of them, or NULL. */
static SDL_Joystick* pads[8];
static int pads_wait = 0;

static bool pad_used(SDL_Joystick* pad)
{
  for (int b = 0; b < SDL_JoystickNumButtons(pad); b++)
    if (SDL_JoystickGetButton(pad, b))
      return true;
  return abs(SDL_JoystickGetAxis(pad, 0)) > 16000 || abs(SDL_JoystickGetAxis(pad, 1)) > 16000;
}

static void pads_note(const char* what)
{
  int open = 0, used = -1;
  for (int i = 0; i < 8; i++) {
    if (pads[i]) open++;
    if (pads[i] && pads[i] == jinfo) used = i;
  }
#ifdef FREEDINK_PSG_RUNTIME
  graphics_log("controllers: %s, open=%d, in use=%d", what, open, used);
#else
  log_info("controllers: %s, open=%d, in use=%d", what, open, used);
#endif
}

/* Call after SDL_JoystickUpdate(). */
void input_follow_pad(void)
{
  bool changed = false;
  for (int i = 0; i < 8; i++)
    if (pads[i] && !SDL_JoystickGetAttached(pads[i])) {
      if (jinfo == pads[i]) jinfo = NULL;
      SDL_JoystickClose(pads[i]);
      pads[i] = NULL;
      changed = true;
    }
  /* Users can sign in at any time: look again about once a second. */
  if (--pads_wait <= 0) {
    pads_wait = 60;
    static int failures = 0;
    for (int d = 0; d < SDL_NumJoysticks(); d++) {
      const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(d);
      int place = -1;
      bool known = false;
      for (int i = 7; i >= 0; i--) {
	if (!pads[i]) place = i;
	else if (SDL_JoystickInstanceID(pads[i]) == id) known = true;
      }
      if (known || place < 0) continue;
      pads[place] = SDL_JoystickOpen(d);
      if (pads[place]) changed = true;
      else if (failures++ < 5) {
	char words[160];
	snprintf(words, sizeof words, "#%d does not open (%s)", d, SDL_GetError());
	pads_note(words);
      }
    }
  }
  if (!jinfo)
    for (int i = 0; i < 8 && !jinfo; i++) jinfo = pads[i];
  if (changed) pads_note("list changed");
  if (jinfo && pad_used(jinfo)) return;
  for (int i = 0; i < 8; i++)
    if (pads[i] && pads[i] != jinfo && pad_used(pads[i])) {
      jinfo = pads[i];
      pads_note("another one is used");
      return;
    }
}

void input_quit(void)
{
  if (joystick == 1)
    {
      for (int i = 0; i < 8; i++)
	if (pads[i]) SDL_JoystickClose(pads[i]);
      memset(pads, 0, sizeof pads);
      jinfo = NULL;
      pads_wait = 0;
      SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
    }
}

void input_set_default_buttons(void)
{
  /* Set default button->action mapping */
  int i = 0;
  for (i = 0; i < NB_BUTTONS; i++)
    input_set_button_action(i, ACTION_NOOP);

  input_set_button_action( 1-1, ACTION_ATTACK);
  input_set_button_action( 2-1, ACTION_MAGIC);
  input_set_button_action( 3-1, ACTION_TALK);
  input_set_button_action( 4-1, ACTION_INVENTORY);
  // PS5 SDL raw button 4 is the physical DualSense touchpad click.
  input_set_button_action( 5-1, ACTION_MAP);
  input_set_button_action( 6-1, ACTION_MAP);
  input_set_button_action( 7-1, ACTION_MENU);
  input_set_button_action( 8-1, ACTION_BUTTON8);
  input_set_button_action( 9-1, ACTION_BUTTON9);
  input_set_button_action(10-1, ACTION_BUTTON10);
#ifdef FREEDINK_HD_INTERFACE
  hd_controller_apply();
#endif
}

int input_get_button_action(int button_index)
{
  if (button_index >= 0 && button_index < NB_BUTTONS)
    {
      return buttons_map[button_index];
    }
  return -1; /* error */
}

/**
 * Set what action will be triggered when button 'button_index' is
 * pressed. Action '0' currently means 'do nothing'.
 */
void input_set_button_action(int button_index, int action_index)
{
  if (button_index >= 0 && button_index < NB_BUTTONS)
    {
      if (action_index >= ACTION_FIRST && action_index < ACTION_LAST)
	buttons_map[button_index] = (buttons_actions)action_index;
      else
	log_error("Attempted to set invalid action %d", action_index);
    }
  else
    {
      log_error("Attempted to set invalid button %d (internal index %d)",
		button_index+1, button_index);
    }
}


void input_reset_justpressed() {
  for (int i = 0; i < SDL_NUM_SCANCODES; i++) {
    scancodejustpressed[i] = 0;
  }
}

void input_update_keyboard(SDL_Event *ev) {
  if (!(ev->type == SDL_KEYDOWN || ev->type == SDL_KEYUP))
    return;
  if (ev->key.repeat)
    return;

  int scancode = ev->key.keysym.scancode;
  scancodestate[scancode] = ev->key.state;

  if (ev->key.state == SDL_PRESSED)
    /* We just changed from "released" to "pressed" */
    scancodejustpressed[scancode] = 1;
  else
    scancodejustpressed[scancode] = 0;
}

void input_reset_mouse() {
  mouse1 = /*false*/0;
}

void input_update_mouse(SDL_Event *ev) {
  if (ev->type != SDL_MOUSEBUTTONDOWN)
    return;

  if (ev->button.button == SDL_BUTTON_LEFT)
    mouse1 = /*true*/1;
  // TODO INPUT: if talk.active, react on MOUSEUP to allow drag & choose
}

/**
 * Reset input before a new game frame
 */
void input_reset() {
  input_reset_justpressed();
  input_reset_mouse();
}

/**
 * Generic for keyboard / mouse input handling.  Stores current state
 * and triggered ("was just pressed") events.
 */
void input_update(SDL_Event *ev) {
  input_update_keyboard(ev);
  input_update_mouse(ev);
}
