// SPDX-License-Identifier: GPL-3.0-or-later
// Enhanced graphics: every drawing call is repeated on the GPU at HD_SCALE times the original size, with the
// player's own enhanced pictures (hd/hdart.pak, made offline) where there are any. The CPU picture stays as it was.
#pragma once
#include "SDL.h"
#include <string>
#include <vector>
class IOGfxSurface;
struct editor_screen_tilerefs;
constexpr int HD_SCALE = 4;

bool hd_enhanced_wanted();              // the player's choice, kept in graphics-settings-v1.cfg
bool hd_enhanced_available();           // hd/hdart.pak is there and readable
bool hd_enhanced_set(bool on);
void hd_art_start(SDL_Renderer *r);     // display opened
void hd_art_quest();                    // another quest was chosen: its own art file hd/ID.pak comes before hdart.pak
void hd_art_stop();                     // before the renderer goes away
bool hd_art_on();                       // draw enhanced pictures now
SDL_Renderer *hd_art_renderer();
void hd_art_frame();                    // once per picture shown: frees textures not used for longest

Uint64 hd_hash(const void *data, size_t n, Uint64 seed = 14695981039346656037ull);
enum { HD_KEY_WHITE = 0, HD_KEY_BLACK = 1, HD_KEY_NONE = 2 };
Uint64 hd_sprite_key(const void *file, size_t n, int transparent);

struct HdPicture { SDL_Texture *texture; bool opaque; };
bool hd_art_get(Uint64 key, int w, int h, HdPicture *out);

// The pictures a new screen is about to show, unpacked together on several cores.
struct HdWanted { Uint64 key; int w, h; };
void hd_art_prefetch(const std::vector<HdWanted> &wanted);
void hd_art_near(const std::vector<HdWanted> &wanted);   // of a screen the player may enter next, see hd_ground_start

// Ground: one picture per map screen, chosen by the 96 tiles it is made of.
void hd_ground_begin(IOGfxSurface **tiles, const editor_screen_tilerefs *refs);
void hd_ground_near(IOGfxSurface **tiles, const editor_screen_tilerefs *refs);  // a screen the player may enter next
void hd_ground_start();                               // after the above: unpack beside the game
void hd_ground_tile(int water, int fire, int cell);   // the next tile drawn is this cell
bool hd_ground_take(SDL_Texture **t, SDL_Rect *src);  // used by the surface

// The ground of a whole other screen, for the sides of a wide picture, see wide.h
bool hd_ground_side(IOGfxSurface **tiles, const editor_screen_tilerefs *refs, HdPicture *out);
bool hd_ground_side_busy(IOGfxSurface **tiles, const editor_screen_tilerefs *refs);   // being unpacked beside the game
void hd_ground_cell(const HdPicture &ground, int cell);   // the next tile drawn is this one
bool hd_art_ready(Uint64 key);                        // on the GPU already, or there is none
bool hd_art_busy(Uint64 key);                         // being unpacked beside the game

struct HdTextLine { std::string text; SDL_Color color; SDL_Rect src, at; };
SDL_Texture *hd_text_texture(const std::vector<HdTextLine> &lines, int w, int h);

// The menus of the HD edition. Their pictures are larger than 640x480 shows, so what is drawn onto their frame is
// noted and repeated on the GPU at HD_SCALE. Pictures must live as long as the game.
namespace hd { struct Font; }
void hd_menu_begin(SDL_Surface *frame, int x, int y);          // forget the last menu; frame's place on the screen
void hd_menu_font(const hd::Font &font, const hd::Font &twice); // the same letters, twice as large
int hd_menu_blit(SDL_Surface *src, const SDL_Rect *s, SDL_Surface *dst, SDL_Rect *d);
int hd_menu_scaled(SDL_Surface *src, const SDL_Rect *s, SDL_Surface *dst, SDL_Rect *d);
int hd_menu_fill(SDL_Surface *dst, const SDL_Rect *d, Uint32 color);
void hd_menu_backdrop(SDL_Surface *src, const SDL_Rect &at);   // goes on, mirrored, beside a wide picture's middle
bool hd_menu_sides(const SDL_Rect &middle, int bar, int light); // draw it, once
// A full-screen picture that has pictures of its own for the bars beside it (the campaign's map): one, 214x480, the
// left bar and the right bar next to each other.
void hd_picture_named(Uint64 key);
bool hd_picture_sides(const SDL_Rect &middle, int bar, int light);
bool hd_menu_show(SDL_Texture *screen);                        // false: nothing noted
