#ifndef IOGFXSURFACESW_H
#define IOGFXSURFACESW_H

#include "IOGfxSurface.h"
#include "SDL.h"
#ifdef FREEDINK_ACCELERATED
#include "hd_art.h"
#include <memory>
#endif

class IOGfxSurfaceSW: public IOGfxSurface {
public:
	SDL_Surface* image;
#ifdef FREEDINK_ACCELERATED
	/* Enhanced graphics, see hd_art.h */
	Uint64 art;                       // which picture this is
	bool buffer;                      // one of the four screens drawn onto
	std::vector<HdTextLine> text;     // the words, for text pictures
	SDL_Texture *mirror;              // large copy of a screen
	std::shared_ptr<SDL_Texture> own; // this picture as it is; held back words keep it after the picture is gone
	void touch(const SDL_Rect *area = NULL); // the CPU picture was drawn on directly: copy it, or that part
	void touchMenu(const SDL_Rect *area = NULL); // the same for a menu of the HD edition, see hd_menu_begin()
	SDL_Texture *mirrorTexture();     // NULL while enhanced graphics are off
	void shade(const SDL_Rect &area, int level); // darker: 256 keeps it, 0 is black
	void showWords(const SDL_Rect &area); // white words that must not fade with the picture
private:
	struct Words { std::shared_ptr<SDL_Texture> t; SDL_Rect dst; };
	std::vector<Words> words;
	void draw(IOGfxSurface *src, const SDL_Rect *srcrect, const SDL_Rect *dstrect, bool stretch, bool nokey);
	void fill(const SDL_Rect *rect, Uint8 r, Uint8 g, Uint8 b);
public:
#endif
	IOGfxSurfaceSW(SDL_Surface* image);
	virtual ~IOGfxSurfaceSW();
	virtual void fill_screen(int num, SDL_Color* palette);
	virtual int fillRect(const SDL_Rect *rect, Uint8 r, Uint8 g, Uint8 b);
	virtual int blit(IOGfxSurface* src, const SDL_Rect* srcrect, SDL_Rect* dstrect);
	virtual int blitStretch(IOGfxSurface* src, const SDL_Rect* srcrect, SDL_Rect* dstrect);
	virtual int blitNoColorKey(IOGfxSurface *src, const SDL_Rect *srcrect, SDL_Rect *dstrect);
	virtual SDL_Surface* screenshot();
	virtual unsigned int getMemUsage();
};

#endif
