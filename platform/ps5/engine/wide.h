// SPDX-License-Identifier: GPL-3.0-or-later
// 16:9: the scenery of the neighbouring screens left and right of the 4:3 picture, and dark stone where there is
// none. The game itself still plays on its 640x480 picture; nothing here changes what happens in it.
#pragma once
#include "SDL.h"
class IOGfxSurfaceSW;
constexpr int WIDE_BAR = 107;            // added on each side, in original pixels: (480 * 16 / 9 - 640) / 2
constexpr int WIDE_STRIP = WIDE_BAR + 20; // the stone frame of the original gives way to the scenery too

// The player's choice, kept in screen-settings-v1.cfg.
enum WideShape { SHAPE_4_3, SHAPE_SCENERY, SHAPE_STONE, SHAPES };
int wide_shape();
bool wide_set_shape(int shape);

void wide_leave(int dir);                // the player walks off the screen: 4 left, 6 right, 8 up, 2 down
void wide_remember();                    // the current screen is being left, by any way
void wide_screen();                      // a screen was drawn: look for its neighbours
void wide_forget();                      // another game was loaded or another quest opened
void wide_covered(bool picture=false);   // a script filled the screen with a colour or a picture
void wide_tick();                        // makes the neighbours ready a little at a time
void wide_compose(bool leaving);         // before the sprites are drawn: both sides without them
void wide_sprite(int h);                 // the part of a sprite that sticks out of the picture
bool wide_waiting();                     // the scrolling should wait a moment for the new sides
void wide_scroll(int dir, int moved);    // during the scrolling to another screen
void wide_quit();                        // before the display closes or changes its colours

struct WideSide { IOGfxSurfaceSW *panel, *strip; float shown, light; bool locked, picture; };
extern bool wide_fill;                   // the loading picture: over the whole width, without its upper quarter (only sky)
bool wide_show(WideSide side[2]);        // false: 4:3
