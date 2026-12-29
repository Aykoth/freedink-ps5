#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "IOGfxDisplaySW.h"
#include "IOGfxSurfaceSW.h"
#include "gfx_palette.h"
#include "ImageLoader.h" /* GFX_ref_pal */ // TODO: break dep

#include "log.h"
extern "C" void fd_checkpoint(const char *);

#ifdef FREEDINK_ACCELERATED
#include "graphics_stats.h"
#include "gfx.h"
#ifdef FREEDINK_HD_INTERFACE
#include "wide.h"
#include "freedink.h"
#include "hd_settings.h"
#endif
#endif

IOGfxDisplaySW::IOGfxDisplaySW(int w, int h, bool truecolor, Uint32 flags)
	: IOGfxDisplay(w, h, truecolor, flags), renderer(NULL),
	  render_texture_linear(NULL), render_texture_nearest(NULL), rgb_screen(NULL) {
#ifdef FREEDINK_ACCELERATED
	screen_texture = NULL;
	SDL_zeroa(side_texture);
#endif
}

IOGfxDisplaySW::~IOGfxDisplaySW() {
	close();
}

#ifdef FREEDINK_ACCELERATED
/* GPU renderer or nothing: the software renderer was retired after the PS5 runs of 2026-12-26. */
bool IOGfxDisplaySW::open() {
#ifdef FREEDINK_HD_INTERFACE
	const int first_w = w, first_h = h;
	if (hd_4k_begin()) {
		SDL_SetHint("SDL_PS5_DISPLAY_MODE", "3840x2160");
		if (openSized()) return true;
		hd_4k_failed();
		w = first_w; h = first_h;
	}
	SDL_SetHint("SDL_PS5_DISPLAY_MODE", "1920x1080");
#endif
	return openSized();
}
bool IOGfxDisplaySW::openSized() {
	const int req_w = w, req_h = h;
	SDL_RendererInfo info;
	SDL_zero(info);
	const char *step = "display";
	/* No SDL_GetWindowSurface before the renderer: SDL would then refuse a GPU one. */
	bool ok = IOGfxDisplay::open();
	if (ok) {
		step = "renderer";
		SDL_ClearError();
		renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
		ok = renderer && SDL_GetRendererInfo(renderer, &info) == 0;
	}
	if (ok) {
		graphics_log("requested=accelerated actual=%s flags=0x%x video=%s window=%dx%d",
			info.name, (unsigned)info.flags, SDL_GetCurrentVideoDriver(), w, h);
		if (!(info.flags & SDL_RENDERER_ACCELERATED)) ok = SDL_SetError("%s is not accelerated", info.name) == 0;
	}
	if (ok) {
		step = "textures";
		ok = SDL_RenderSetLogicalSize(renderer, w, h) == 0 && createRenderTexture(req_w, req_h);
	}
	if (!ok) {
		graphics_log("requested=accelerated %s failed: %s", step, SDL_GetError());
		log_error("Unable to start accelerated graphics (%s): %s", step, SDL_GetError());
		close();
		return false;
	}
	SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
	graphics_stats_reset(info.name);
	hd_art_start(renderer);
	return true;
}

bool IOGfxDisplaySW::presentScreen(SDL_Surface *image) {
	if (!renderer || !image) return false;
	if (!screen_texture)
		screen_texture = SDL_CreateTexture(renderer, image->format->format,
			SDL_TEXTUREACCESS_STREAMING, image->w, image->h);
	if (!screen_texture || SDL_UpdateTexture(screen_texture, NULL, image->pixels, image->pitch) < 0
	    || SDL_RenderClear(renderer) < 0 || SDL_RenderCopy(renderer, screen_texture, NULL, NULL) < 0) {
		graphics_log("presentScreen failed: %s", SDL_GetError());
		return false;
	}
	SDL_RenderPresent(renderer);
	return true;
}
#else
bool IOGfxDisplaySW::open() {
	int req_w = w;
	int req_h = h;

	if (!IOGfxDisplay::open()) return false;
	if (!createRenderer()) return false;
	if (!createRenderTexture(req_w, req_h)) return false;

	return true;
}
#endif

void IOGfxDisplaySW::close() {
#ifdef FREEDINK_ACCELERATED
	hd_art_stop();
#endif
	if (render_texture_linear) SDL_DestroyTexture(render_texture_linear);
	render_texture_linear = NULL;
	if (render_texture_nearest) SDL_DestroyTexture(render_texture_nearest);
	render_texture_nearest = NULL;
#ifdef FREEDINK_ACCELERATED
	if (screen_texture) SDL_DestroyTexture(screen_texture);
	screen_texture = NULL;
	for (SDL_Texture *&t : side_texture) { if (t) SDL_DestroyTexture(t); t = NULL; }
	graphics_stats_flush();
#endif
	if (rgb_screen) SDL_FreeSurface(rgb_screen);
	rgb_screen = NULL;

	if (renderer) SDL_DestroyRenderer(renderer);
	renderer = NULL;

	IOGfxDisplay::close();
}

#ifndef FREEDINK_ACCELERATED
bool IOGfxDisplaySW::createRenderer() {

    fprintf(stderr, "\n[PS5-DBG] Checking window surface\n");
    fflush(stderr);

    SDL_ClearError();

    char probe[512]; int pw=0,ph=0; SDL_GetWindowSizeInPixels(window,&pw,&ph); snprintf(probe,sizeof(probe),"window pixels %d x %d\n",pw,ph); fd_checkpoint(probe);
    for(int i=0;i<2;i++) { SDL_ClearError(); SDL_Surface *test=SDL_CreateRGBSurfaceWithFormat(0,i?pw:640,i?ph:480,32,SDL_PIXELFORMAT_ARGB8888); snprintf(probe,sizeof(probe),"independent surface %d ptr=%p error=%s\n",i,(void*)test,SDL_GetError()); fd_checkpoint(probe); if(test) SDL_FreeSurface(test); }
    SDL_Surface *surface = SDL_GetWindowSurface(window);

    if (surface == NULL) {
        fprintf(stderr, "[PS5-DBG] SDL_GetWindowSurface FAILED: %s\n",
            SDL_GetError());
    } else {
        fprintf(stderr, "[PS5-DBG] SDL_GetWindowSurface SUCCESS\n");
        fprintf(stderr, "[PS5-DBG] Surface dimensions: %d x %d\n",
            surface->w, surface->h);
        fprintf(stderr, "[PS5-DBG] Surface pitch: %d\n",
            surface->pitch);
        fprintf(stderr, "[PS5-DBG] Surface bits per pixel: %d\n",
            surface->format->BitsPerPixel);
    }

    fflush(stderr);

    fprintf(stderr, "\n[PS5-DBG] Checking renderer drivers\n");
    fprintf(stderr, "[PS5-DBG] Current video driver: %s\n",
        SDL_GetCurrentVideoDriver() ?
        SDL_GetCurrentVideoDriver() : "NULL");

    fprintf(stderr, "[PS5-DBG] Number of render drivers: %d\n",
        SDL_GetNumRenderDrivers());

    for (int i = 0; i < SDL_GetNumRenderDrivers(); i++) {
        SDL_RendererInfo info;

        if (SDL_GetRenderDriverInfo(i, &info) == 0) {
            fprintf(stderr, "[PS5-DBG] Renderer %d: %s | flags: %u\n",
                i, info.name, info.flags);
        }
    }

    fflush(stderr);

    fprintf(stderr, "\n[PS5-DBG] Creating software renderer\n");

    SDL_ClearError();

    #ifdef FREEDINK_PS5
    char msg[512];
    snprintf(msg,sizeof(msg),"surface=%p drivers=%d error=%s\n",(void*)surface,SDL_GetNumRenderDrivers(),SDL_GetError()); fd_checkpoint(msg);
    if (!surface) return false;
    fd_checkpoint("before SDL_CreateSoftwareRenderer\n");
    renderer = SDL_CreateSoftwareRenderer(surface);
    snprintf(msg,sizeof(msg),"software renderer=%p error=%s\n",(void*)renderer,SDL_GetError()); fd_checkpoint(msg);
#else
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
#endif

    if (renderer == NULL) {
        fprintf(stderr, "[PS5-DBG] SDL_CreateRenderer FAILED: %s\n",
            SDL_GetError());
        fflush(stderr);

        log_error("Unable to create renderer: %s", SDL_GetError());
        return false;
    }

    fprintf(stderr, "[PS5-DBG] SDL_CreateRenderer SUCCESS\n");
    fflush(stderr);

    SDL_RenderSetLogicalSize(renderer, w, h);

    return true;
}
#endif

/**
 * Screen-like destination texture
 */
bool IOGfxDisplaySW::createRenderTexture(int w, int h) {
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "best");
	render_texture_linear = SDL_CreateTexture(renderer,
		SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, w, h);
	if (render_texture_linear == NULL) {
		log_error("Unable to create render texture: %s", SDL_GetError());
		return false;
	}

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
	render_texture_nearest = SDL_CreateTexture(renderer,
		SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, w, h);
	if (render_texture_nearest == NULL) {
		log_error("Unable to create debug render texture: %s", SDL_GetError());
		return false;
	}

	Uint32 render_texture_format;
	Uint32 Rmask, Gmask, Bmask, Amask; int bpp;
	SDL_QueryTexture(render_texture_linear, &render_texture_format, NULL, NULL, NULL);
	SDL_PixelFormatEnumToMasks(render_texture_format, &bpp,
			&Rmask, &Gmask, &Bmask, &Amask);
	/* Always there: gfx_set_truecolor() can switch to 8-bit later. */
	rgb_screen = SDL_CreateRGBSurface(0, w, h, bpp, Rmask, Gmask, Bmask, Amask);

	return true;
}

static void logRendererInfo(SDL_RendererInfo* info) {
	log_info("  Renderer driver: %s", info->name);
	log_info("  Renderer flags:");
	if (info->flags & SDL_RENDERER_SOFTWARE)
		log_info("    SDL_RENDERER_SOFTWARE");
	if (info->flags & SDL_RENDERER_ACCELERATED)
		log_info("    SDL_RENDERER_ACCELERATED");
	if (info->flags & SDL_RENDERER_PRESENTVSYNC)
		log_info("    SDL_RENDERER_PRESENTVSYNC");
	if (info->flags & SDL_RENDERER_TARGETTEXTURE)
		log_info("    SDL_RENDERER_TARGETTEXTURE");
	log_info("  Renderer texture formats:");
	for (unsigned int i = 0; i < info->num_texture_formats; i++)
		log_info("    %s", SDL_GetPixelFormatName(info->texture_formats[i]));
	log_info("  Renderer max texture width: %d", info->max_texture_width);
	log_info("  Renderer max texture height: %d", info->max_texture_height);
}

void IOGfxDisplaySW::logRenderersInfo() {
	log_info("Current renderer:\n");
	SDL_RendererInfo info;
	SDL_GetRendererInfo(renderer, &info);
	logRendererInfo(&info);

	log_info("Available renderers:");
	for (int i = 0; i < SDL_GetNumRenderDrivers(); i++) {
		SDL_RendererInfo info;
		SDL_GetRenderDriverInfo(i, &info);
		log_info("%d:\n", i);
		logRendererInfo(&info);
	}
}

void IOGfxDisplaySW::logRenderTextureInfo() {
	Uint32 format;
	int access, w, h;
	SDL_QueryTexture(render_texture_linear, &format, &access, &w, &h);
	log_info("Render texture: format: %s", SDL_GetPixelFormatName(format));
	char* str_access;
	switch(access) {
	case SDL_TEXTUREACCESS_STATIC:
		str_access = "SDL_TEXTUREACCESS_STATIC"; break;
	case SDL_TEXTUREACCESS_STREAMING:
		str_access = "SDL_TEXTUREACCESS_STREAMING"; break;
	case SDL_TEXTUREACCESS_TARGET:
		str_access = "SDL_TEXTUREACCESS_TARGET"; break;
	default:
		str_access = "Unknown!"; break;
	}
	log_info("Render texture: access: %s", str_access);
	log_info("Render texture: width : %d", w);
	log_info("Render texture: height: %d", h);
	Uint32 Rmask, Gmask, Bmask, Amask; int bpp;
	SDL_PixelFormatEnumToMasks(format, &bpp,
			&Rmask, &Gmask, &Bmask, &Amask);
	log_info("Render texture: bpp   : %d", bpp);
	log_info("Render texture: masks : %08x %08x %08x %08x", Rmask, Gmask, Bmask, Amask);
}

void IOGfxDisplaySW::logDisplayInfo() {
	log_info("FreeDink graphics mode: IOGfxDisplaySW");
	IOGfxDisplay::logDisplayInfo();
	logRenderersInfo();
	logRenderTextureInfo();
}



void IOGfxDisplaySW::clear() {
    SDL_RenderClear(renderer);
}

void gfx_fade_apply(SDL_Surface* screen, int brightness) {
	/* Check SDL_blit.h in the SDL source code for guidance */
	SDL_LockSurface(screen);
	/* Progress per pixel rather than per byte */
	int remainder = (screen->pitch - (screen->w * screen->format->BytesPerPixel))
			  / screen->format->BytesPerPixel;
	/* Using aligned Uint32 is faster than working with Uint8 values */
	Uint32 *p = (Uint32*)screen->pixels;
	int height = screen->h;
	while (height--) {
		int x;
		for (x = 0; x < screen->w; x++) {
			/* Assume that pixel order is RGBA */
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
			if (*p != 0x00FFFFFF) { // skip white
#else
			if (*p != 0xFFFFFF00) { // TODO: I need a PPC tester for this
#endif
				*((Uint8*)p)   = *((Uint8*)p)   * brightness >> 8;
				*((Uint8*)p+1) = *((Uint8*)p+1) * brightness >> 8;
				*((Uint8*)p+2) = *((Uint8*)p+2) * brightness >> 8;
			}
			p++;
		}
		p += remainder;
	}
	SDL_UnlockSurface(screen);
}

#if defined(FREEDINK_ACCELERATED) && defined(FREEDINK_HD_INTERFACE)
bool IOGfxDisplaySW::drawSides(const SDL_Rect &middle) {
	WideSide side[2];
	if (middle.w >= w || !wide_show(side)) return true;
	SDL_Color colors[256];
	float light = SDL_clamp(brightness, 0, 256) / 256.f;
	if (!truecolor && side[0].picture) memcpy(colors, GFX_ref_pal, sizeof colors);  /* the picture has colours of its own */
	else if (!truecolor) gfx_palette_get_phys(colors);
	const float f = middle.h / 480.f;
	bool ok = true;
	for (int i = 0; i < 4; i++) {
		IOGfxSurfaceSW *from = i & 1 ? side[i / 2].strip : side[i / 2].panel;
		if (!from) continue;
		SDL_Texture *t = from->mirrorTexture();
		if (!t) {
			if (!side_texture[i]) side_texture[i] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGB888, SDL_TEXTUREACCESS_STREAMING, from->w, from->h);
			t = side_texture[i];
			SDL_Surface *image = from->image, *rgb = image;
			if (!truecolor) {      /* same colours as the picture in the middle */
				rgb = SDL_CreateRGBSurfaceWithFormat(0, image->w, image->h, 32, SDL_PIXELFORMAT_RGB888);
				SDL_Color keep[256];
				memcpy(keep, image->format->palette->colors, sizeof keep);
				SDL_SetPaletteColors(image->format->palette, colors, 0, 256);
				ok = rgb && SDL_BlitSurface(image, NULL, rgb, NULL) == 0 && ok;
				SDL_SetPaletteColors(image->format->palette, keep, 0, 256);
			}
			ok = t && rgb && SDL_UpdateTexture(t, NULL, rgb->pixels, rgb->pitch) == 0 && ok;
			if (rgb != image) SDL_FreeSurface(rgb);
			if (!t) continue;
			SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
		}
		const bool strip = i & 1, right = i / 2;
		const float shown = strip ? side[i / 2].shown : 1;
		if (shown <= 0) continue;
		/* The panel and a locked screen's scenery stay outside the picture; else the scenery covers the stone frame. */
		const bool outside = !strip || side[i / 2].locked;
		const float unit = from->mirrorTexture() ? HD_SCALE : 1;
		const int part = outside ? WIDE_BAR : WIDE_STRIP, skip = outside && right ? WIDE_STRIP - WIDE_BAR : 0;
		SDL_Rect src = {int(skip * unit), 0, int(part * unit), int(from->h * unit)};
		SDL_FRect dst = {middle.x + f * (right ? 620 + skip : -WIDE_BAR), float(middle.y), part * f, from->h * f};
		const Uint8 c = Uint8(255 * light * (strip && side[i / 2].locked ? 0.4f : 1.f));
		SDL_SetTextureColorMod(t, c, c, c);
		SDL_SetTextureAlphaMod(t, Uint8(255 * shown));
		SDL_SetTextureBlendMode(t, shown < 1 ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
		ok = SDL_RenderCopyF(renderer, t, &src, &dst) == 0 && ok;
		SDL_SetTextureColorMod(t, 255, 255, 255);
		SDL_SetTextureAlphaMod(t, 255);
		SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE);
	}
	return ok;
}
#endif

void IOGfxDisplaySW::flip(IOGfxSurface* backbuffer, SDL_Rect* dstrect,
						  bool interpolation, bool hwflip) {
	/* For now we do all operations on the CPU side and perform a big
	   texture update at each frame; this is necessary to support
	   palette and fade_down/fade_up. */

#ifdef FREEDINK_ACCELERATED
	GraphicsFrame frame;
	frame.start = SDL_GetPerformanceCounter();
#endif
	/* Convert to destination buffer format */
	SDL_Surface* source = dynamic_cast<IOGfxSurfaceSW*>(backbuffer)->image;

	if (truecolor && brightness < 256)
		gfx_fade_apply(source, brightness);

	if (truecolor) {
		if (source->format->format != getFormat())
			log_error("Wrong backbuffer format");
	} else {
		/* Convert 8-bit buffer for truecolor texture upload */

		/* Use "physical" screen palette - use SDL_SetPaletteColors to invalidate SDL cache */
		SDL_Color pal_bak[256];
		SDL_Color pal_phys[256];
		memcpy(pal_bak, source->format->palette->colors, sizeof(pal_bak));
		gfx_palette_get_phys(pal_phys);
		SDL_SetPaletteColors(source->format->palette, pal_phys, 0, 256);

		if (SDL_BlitSurface(source, NULL, rgb_screen, NULL) < 0) {
			log_error("ERROR: 8-bit->truecolor conversion failed: %s", SDL_GetError());
		}
		SDL_SetPaletteColors(source->format->palette, pal_bak, 0, 256);

		source = rgb_screen;
	}

#ifdef FREEDINK_ACCELERATED
	SDL_Texture *texture = interpolation ? render_texture_linear : render_texture_nearest;
	frame.converted = SDL_GetPerformanceCounter();
	IOGfxSurfaceSW *enhanced = interpolation ? dynamic_cast<IOGfxSurfaceSW*>(backbuffer) : NULL;
	if (enhanced && enhanced->mirrorTexture()) texture = enhanced->mirror; else enhanced = NULL;
	bool ok = enhanced || SDL_UpdateTexture(texture, NULL, source->pixels, source->pitch) == 0;
	frame.uploaded = SDL_GetPerformanceCounter();
	/* Several callers present without clear(). A GPU back buffer does not keep
	   the last frame, so the side bars must be cleared every time. */
	if (hwflip) ok = SDL_RenderClear(renderer) == 0 && ok;
	if (enhanced) {
		const Uint8 b = brightness >= 256 ? 255 : brightness <= 0 ? 0 : Uint8(brightness * 255 / 256);
		SDL_SetTextureColorMod(texture, b, b, b);
	}
	const SDL_Rect *part = NULL;
#ifdef FREEDINK_HD_INTERFACE
	SDL_Rect lower, screen = {0, 0, w, h};
	if (wide_fill && hwflip && dstrect && dstrect->w < w && wide_shape() != SHAPE_4_3
	    && SDL_QueryTexture(texture, NULL, NULL, &lower.w, &lower.h) == 0) {
		const int seen = lower.w * h / w;
		lower = {0, lower.h - seen, lower.w, seen}; part = &lower; dstrect = &screen;
	}
#endif
	ok = SDL_RenderCopy(renderer, texture, part, dstrect) == 0 && ok;
	if (enhanced) {
		SDL_SetTextureColorMod(texture, 255, 255, 255);
		enhanced->showWords(dstrect ? *dstrect : SDL_Rect{0, 0, w, h});
		hd_art_frame();
	}
#ifdef FREEDINK_HD_INTERFACE
	if (hwflip && dstrect && backbuffer == IOGFX_backbuffer) {
		const int bar = dstrect->w < w && wide_shape() != SHAPE_4_3 ? WIDE_BAR : 0;
		const bool done = hd_menu_sides(*dstrect, bar, brightness) || (showb.active && hd_picture_sides(*dstrect, bar, brightness));
		ok = (done || drawSides(*dstrect)) && ok;
	}
#endif
	if (!ok) graphics_stats_error(SDL_GetError());
	if (hwflip) {
		frame.drawn = SDL_GetPerformanceCounter();
		SDL_RenderPresent(renderer);
		frame.presented = SDL_GetPerformanceCounter();
		graphics_stats_frame(frame);
#ifdef FREEDINK_HD_INTERFACE
		static int shown = 0;
		if (shown < 3 && ++shown == 3) hd_4k_works();
#endif
	}
#else
	if (interpolation) {
		SDL_UpdateTexture(render_texture_linear, NULL, source->pixels, source->pitch);
		SDL_RenderCopy(renderer, render_texture_linear, NULL, dstrect);
	} else {
		SDL_UpdateTexture(render_texture_nearest, NULL, source->pixels, source->pitch);
		SDL_RenderCopy(renderer, render_texture_nearest, NULL, dstrect);
	}

	if (hwflip) {
        SDL_RenderPresent(renderer);
#ifdef FREEDINK_PS5
        if (SDL_UpdateWindowSurface(window)<0) log_error("Window surface update: %s",SDL_GetError());
#endif
    }
#endif
}

void IOGfxDisplaySW::onSizeChange(int w, int h) {
	this->w = w;
	this->h = h;
	SDL_RenderSetLogicalSize(renderer, w, h);
}

SDL_Surface* IOGfxDisplaySW::screenshot(SDL_Rect* rect) {
	Uint32 Rmask=0, Gmask=0, Bmask=0, Amask=0; int bpp=0;
	SDL_PixelFormatEnumToMasks(SDL_PIXELFORMAT_RGBA8888, &bpp,
		&Rmask, &Gmask, &Bmask, &Amask);
	SDL_Surface* surface = SDL_CreateRGBSurface(0,
		rect->w, rect->h, 32, Rmask, Gmask, Bmask, Amask);

	if (SDL_RenderReadPixels(renderer,
	    rect, SDL_PIXELFORMAT_RGBA8888,
	    surface->pixels, surface->pitch) < 0) {
		log_error("IOGfxDisplaySW::screenshot: %s", SDL_GetError());
		SDL_FreeSurface(surface);
		return NULL;
	}

	return surface;
}

IOGfxSurface* IOGfxDisplaySW::upload(SDL_Surface* image) {
	/* Set RLE encoding to save memory space and improve perfs if colorkey */
	SDL_SetSurfaceRLE(image, SDL_TRUE);
	/* Force RLE-encode */
	SDL_LockSurface(image);
	SDL_UnlockSurface(image);

	return new IOGfxSurfaceSW(image);
}

IOGfxSurface* IOGfxDisplaySW::allocBuffer(int surfW, int surfH) {
	Uint32 Rmask=0, Gmask=0, Bmask=0, Amask=0; int bpp=0;
	SDL_PixelFormatEnumToMasks(getFormat(), &bpp, &Rmask, &Gmask, &Bmask, &Amask);
	SDL_Surface* image = SDL_CreateRGBSurface(0, surfW, surfH, bpp, Rmask, Gmask, Bmask, Amask);

	/* When a new image is loaded in DX, it's color-converted using the
	   main palette (possibly altering the colors to match the palette);
	   currently we emulate that by wrapping SDL_LoadBMP, converting
	   image to the internal palette at load time - and we never change
	   the buffer's palette again, so we're sure there isn't any
	   conversion even if we change the screen palette: */
	if (!truecolor)
		SDL_SetPaletteColors(image->format->palette, GFX_ref_pal, 0, 256);

	IOGfxSurfaceSW *screen = new IOGfxSurfaceSW(image);
#ifdef FREEDINK_ACCELERATED
	screen->buffer = true;
#endif
	return screen;
}
