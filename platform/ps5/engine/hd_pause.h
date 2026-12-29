// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SDL.h"
bool hd_pause_render(SDL_Surface *target);
bool hd_pause_audio_input(SDL_Surface *target, Uint32 now);
void hd_pause_audio_reset();
void hd_pause_opened();

bool hd_load_render(SDL_Surface *target);
