#ifndef IOGFXDISPLAYSW_H
#define IOGFXDISPLAYSW_H

#include "IOGfxDisplay.h"

class IOGfxDisplaySW: public IOGfxDisplay {
private:
	SDL_Renderer* renderer;
	/* Streaming texture to push software buffer -> hardware */
	SDL_Texture* render_texture_linear;
	/* Non-interpolated texture for printing raw textures during tests screenshots */
	SDL_Texture* render_texture_nearest;
	/* Intermediary texture to convert 8bit->24bit in non-truecolor */
	SDL_Surface *rgb_screen;
#ifdef FREEDINK_ACCELERATED
	/* Full-screen texture for presentScreen(), created on first use. */
	SDL_Texture *screen_texture;
	/* Panels and strips of a wide picture while they come from the CPU, see wide.h */
	SDL_Texture *side_texture[4];
	bool drawSides(const SDL_Rect &middle);
#endif

public:
	IOGfxDisplaySW(int w, int h, bool truecolor, Uint32 flags);
	virtual ~IOGfxDisplaySW();

	virtual bool open();
#ifdef FREEDINK_ACCELERATED
	bool openSized();
#endif
	virtual void close();
	virtual void logDisplayInfo();

	virtual void clear();
	virtual void onSizeChange(int w, int h);
	virtual IOGfxSurface* upload(SDL_Surface* s);
	virtual IOGfxSurface* allocBuffer(int surfW, int surfH);
	virtual void flip(IOGfxSurface* backbuffer, SDL_Rect* dstrect,
					  bool interpolation, bool hwflip);

	virtual SDL_Surface* screenshot(SDL_Rect* rect);

	bool createRenderer();
	void logRenderersInfo();

	bool createRenderTexture(int w, int h);
#ifdef FREEDINK_ACCELERATED
	/* Show a window-sized CPU image. Replaces SDL_GetWindowSurface and
	   SDL_UpdateWindowSurface, which SDL forbids next to a renderer. */
	bool presentScreen(SDL_Surface *image);
#endif
	void logRenderTextureInfo();
};

#endif
