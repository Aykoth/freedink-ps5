#ifndef FREEDINK_PS5_PACKED_SPRITE_ALPHA_H
#define FREEDINK_PS5_PACKED_SPRITE_ALPHA_H

#include "SDL.h"

// Convert a decoded 32-bit packed bitmap without taking ownership of it.
SDL_Surface *ps5_prepare_packed_alpha(SDL_Surface *image, bool black, bool leftalign);

// Preserve ordinary SDL blits; composite tagged RGBA sprites into indexed
// destinations explicitly, where SDL's palette lookup can alter alpha=0 pixels.
int ps5_blit_packed_alpha(SDL_Surface *src, const SDL_Rect *srcrect,
                          SDL_Surface *dst, SDL_Rect *dstrect);

#endif
