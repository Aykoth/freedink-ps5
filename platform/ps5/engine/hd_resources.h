// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "SDL.h"

namespace hd {
struct Glyph {
    SDL_Rect source;
    int dx, dy, advance;
};

struct Font {
    SDL_Surface *atlas;
    Glyph glyph[256];
    int line, space;
    // Only printable ASCII is accepted for the initial menu.
    Sint8 kern[95][95];

    // Return the pen advance, or -1 when the label needs the classic renderer.
    int text(const char *label, SDL_Surface *target = nullptr, int x = 0, int y = 0) const;
};

// Told of every letter drawn, with its place in 1x pen coordinates; see hd_menu_begin().
extern void (*letter_drawn)(const Font &font, unsigned c, SDL_Surface *target, int pen_x, int y);

// Caller owns returned surfaces. Font output must be empty on entry.
SDL_Surface *texture(const char *path, bool straight_alpha = false);
bool font(const char *path, Font &out);
}
