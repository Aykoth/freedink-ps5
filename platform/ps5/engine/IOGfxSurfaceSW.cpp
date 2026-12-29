#include "IOGfxSurfaceSW.h"
#include "packed_sprite_alpha.h"

#include "SDL.h"
#include "SDL2_rotozoom.h"

#include "log.h"
#ifdef FREEDINK_ACCELERATED
#include "IOGfxDisplay.h"
#include "graphics_stats.h"
#endif

IOGfxSurfaceSW::IOGfxSurfaceSW(SDL_Surface* image)
: IOGfxSurface(image->w, image->h) {
	this->image = image;
#ifdef FREEDINK_ACCELERATED
	art = 0; buffer = false; mirror = NULL;
#endif
}

IOGfxSurfaceSW::~IOGfxSurfaceSW() {
	SDL_FreeSurface(image);
#ifdef FREEDINK_ACCELERATED
	if (mirror && hd_art_renderer()) SDL_DestroyTexture(mirror);
#endif
}

#ifdef FREEDINK_ACCELERATED
extern IOGfxDisplay *g_display;
static void hd_free(SDL_Texture *t) { if (t && hd_art_renderer()) SDL_DestroyTexture(t); }  // later the renderer freed it
static bool hd_check(bool ok) { if (!ok) graphics_stats_error(SDL_GetError()); return ok; }

SDL_Texture *IOGfxSurfaceSW::mirrorTexture() {
	if (!buffer || !hd_art_on()) {
		if (mirror && hd_art_renderer()) SDL_DestroyTexture(mirror);
		mirror = NULL;
		return NULL;
	}
	if (!mirror) {
		mirror = SDL_CreateTexture(hd_art_renderer(), SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w * HD_SCALE, h * HD_SCALE);
		if (!hd_check(mirror != NULL)) return NULL;
		SDL_SetTextureScaleMode(mirror, SDL_ScaleModeLinear);
		SDL_SetTextureBlendMode(mirror, SDL_BLENDMODE_NONE);
		touch();
	}
	return mirror;
}

void IOGfxSurfaceSW::touch(const SDL_Rect *area) {
	if (!mirrorTexture()) return;
	if (!area) words.clear();
	SDL_Texture *t = SDL_CreateTextureFromSurface(hd_art_renderer(), image);
	if (!hd_check(t != NULL)) return;
	SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE);
	SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
	SDL_SetRenderTarget(hd_art_renderer(), mirror);
	SDL_Rect d = {0, 0, w * HD_SCALE, h * HD_SCALE};
	if (area) d = {area->x * HD_SCALE, area->y * HD_SCALE, area->w * HD_SCALE, area->h * HD_SCALE};
	hd_check(SDL_RenderCopy(hd_art_renderer(), t, area, &d) == 0);
	SDL_SetRenderTarget(hd_art_renderer(), NULL);
	SDL_DestroyTexture(t);
}

void IOGfxSurfaceSW::touchMenu(const SDL_Rect *area) {
	if (!hd_menu_show(mirrorTexture())) touch(area);
	else if (!area) words.clear();
}

void IOGfxSurfaceSW::fill(const SDL_Rect *rect, Uint8 r, Uint8 g, Uint8 b) {
	if (!mirrorTexture()) return;
	SDL_Renderer *R = hd_art_renderer();
	SDL_SetRenderTarget(R, mirror);
	SDL_SetRenderDrawColor(R, r, g, b, 255);
	if (rect) {
		SDL_Rect d = {rect->x * HD_SCALE, rect->y * HD_SCALE, rect->w * HD_SCALE, rect->h * HD_SCALE};
		hd_check(SDL_RenderFillRect(R, &d) == 0);
	} else { hd_check(SDL_RenderClear(R) == 0); words.clear(); }
	SDL_SetRenderDrawColor(R, 0, 0, 0, 255);
	SDL_SetRenderTarget(R, NULL);
}

void IOGfxSurfaceSW::shade(const SDL_Rect &area, int level) {
	SDL_Rect all = {0, 0, w, h}, r;
	if (level >= 256 || !SDL_IntersectRect(&all, &area, &r)) return;
	const int bytes = image->format->BytesPerPixel;
	Uint8 dark[256];
	if (bytes == 1) for (int i = 0; i < 256; i++) {
		const SDL_Color c = image->format->palette->colors[i];
		dark[i] = Uint8(SDL_MapRGB(image->format, c.r * level >> 8, c.g * level >> 8, c.b * level >> 8));
	}
	for (int y = r.y; y < r.y + r.h; y++) {
		Uint8 *p = static_cast<Uint8 *>(image->pixels) + y * image->pitch + r.x * bytes;
		for (int i = 0; i < r.w * bytes; i++) p[i] = bytes == 1 ? dark[p[i]] : Uint8(p[i] * level >> 8);
	}
	if (!mirrorTexture()) return;
	SDL_Renderer *R = hd_art_renderer();
	SDL_SetRenderTarget(R, mirror);
	SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_BLEND);
	SDL_SetRenderDrawColor(R, 0, 0, 0, Uint8(255 - level * 255 / 256));
	const SDL_Rect d = {r.x * HD_SCALE, r.y * HD_SCALE, r.w * HD_SCALE, r.h * HD_SCALE};
	hd_check(SDL_RenderFillRect(R, &d) == 0);
	SDL_SetRenderDrawBlendMode(R, SDL_BLENDMODE_NONE);
	SDL_SetRenderDrawColor(R, 0, 0, 0, 255);
	SDL_SetRenderTarget(R, NULL);
}

void IOGfxSurfaceSW::draw(IOGfxSurface *source, const SDL_Rect *srcrect, const SDL_Rect *dstrect, bool stretch, bool nokey) {
	GraphicsTimer timer(STEP_DRAW);
	SDL_Texture *t = NULL; SDL_Rect ground; const bool on_ground = hd_ground_take(&t, &ground);
	if (!mirrorTexture()) return;
	SDL_Renderer *R = hd_art_renderer();
	IOGfxSurfaceSW *src = dynamic_cast<IOGfxSurfaceSW*>(source);
	SDL_Rect s = srcrect ? *srcrect : SDL_Rect{0, 0, src->w, src->h};
	SDL_Rect d = {dstrect ? dstrect->x : 0, dstrect ? dstrect->y : 0, stretch ? dstrect->w : s.w, stretch ? dstrect->h : s.h};
	if (s.w <= 0 || s.h <= 0 || d.w <= 0 || d.h <= 0) return;
	int scale = HD_SCALE; SDL_BlendMode blend = SDL_BLENDMODE_BLEND; HdPicture p;
	if (on_ground) { s = ground; scale = 1; blend = SDL_BLENDMODE_NONE; }
	else if (src->buffer) {
		t = src->mirrorTexture(); blend = SDL_BLENDMODE_NONE;
		if (!srcrect && !dstrect) words.clear();
	}
	else if (hd_art_get(src->art, src->w, src->h, &p) && (!nokey || p.opaque)) t = p.texture;
	else {
		if (!src->own) {
			if (!src->text.empty()) src->own.reset(hd_text_texture(src->text, src->w, src->h), hd_free);
			if (!src->own) {
				src->text.clear();
				src->own.reset(SDL_CreateTextureFromSurface(R, src->image), hd_free);
				if (src->own) SDL_SetTextureScaleMode(src->own.get(), SDL_ScaleModeNearest);
			}
		}
		t = src->own.get();
		if (src->text.empty()) scale = 1;
		if (nokey) blend = SDL_BLENDMODE_NONE;
	}
	if (!hd_check(t != NULL)) return;
	if (!on_ground) { s.x *= scale; s.y *= scale; s.w *= scale; s.h *= scale; }
	d.x *= HD_SCALE; d.y *= HD_SCALE; d.w *= HD_SCALE; d.h *= HD_SCALE;
	if (!src->text.empty() && !on_ground && !srcrect && g_display->brightness < 256) {
		words.push_back({src->own, d});     // stays readable while the picture is dark, like the original's white
		return;
	}
	SDL_SetTextureBlendMode(t, blend);
	SDL_SetRenderTarget(R, mirror);
	hd_check(SDL_RenderCopy(R, t, &s, &d) == 0);
	SDL_SetRenderTarget(R, NULL);
}

void IOGfxSurfaceSW::showWords(const SDL_Rect &area) {
	const float fx = float(area.w) / (w * HD_SCALE), fy = float(area.h) / (h * HD_SCALE);
	for (const Words &q : words) {
		SDL_FRect d = {area.x + q.dst.x * fx, area.y + q.dst.y * fy, q.dst.w * fx, q.dst.h * fy};
		SDL_SetTextureBlendMode(q.t.get(), SDL_BLENDMODE_BLEND);
		hd_check(SDL_RenderCopyF(hd_art_renderer(), q.t.get(), NULL, &d) == 0);
	}
	words.clear();
}
#define HD(...) __VA_ARGS__
#else
#define HD(...)
#endif

/* Function specifically made for Dink'C fill_screen() */
void IOGfxSurfaceSW::fill_screen(int num, SDL_Color* palette) {
	/* Warning: palette indexes 0 and 255 are hard-coded
	   to black and white (cf. gfx_palette.c). */
	if (image->format->format == SDL_PIXELFORMAT_INDEX8)
		SDL_FillRect(image, NULL, num);
	else
		SDL_FillRect(image, NULL, SDL_MapRGB(image->format, palette[num].r, palette[num].g, palette[num].b));
	HD(fill(NULL, palette[num].r, palette[num].g, palette[num].b);)
}

int IOGfxSurfaceSW::fillRect(const SDL_Rect *rect, Uint8 r, Uint8 g, Uint8 b) {
	HD(fill(rect, r, g, b);)
	return SDL_FillRect(image, rect, SDL_MapRGB(image->format, r, g, b));
}


int IOGfxSurfaceSW::blit(IOGfxSurface* src, const SDL_Rect* srcrect, SDL_Rect* dstrect) {
	if (src == NULL)
		return SDL_SetError("IOGfxSurfaceSW::blit: passed a NULL surface");
	SDL_Surface* src_sdl = dynamic_cast<IOGfxSurfaceSW*>(src)->image;
	HD(draw(src, srcrect, dstrect, false, false);)
	return ps5_blit_packed_alpha(src_sdl, srcrect, image, dstrect);
}

/**
 * Blit and resize so that 'src' fits in 'dst_rect'
 */
int gfx_blit_stretch(SDL_Surface *src_surf, const SDL_Rect *src_rect_opt,
		SDL_Surface *dst_surf, SDL_Rect *dst_rect) {
	int retval = -1;
	if (!src_surf || !dst_surf || !dst_rect) return SDL_SetError("Missing blit surface");
	SDL_Rect src_rect;
	if (src_rect_opt == NULL) {
		src_rect.x = 0;
		src_rect.y = 0;
		src_rect.w = src_surf->w;
		src_rect.h = src_surf->h;
	} else {
		src_rect = *src_rect_opt;
	}

	if (src_rect.w == 0 || src_rect.h == 0)
		return 0;  // OK, ignore drawing, and don't mess sx/sy below

	double sx = 1.0 * dst_rect->w / src_rect.w;
	double sy = 1.0 * dst_rect->h / src_rect.h;
	/* In principle, double's are precise up to 15 decimal digits */
	if (fabs(sx-1) > 1e-10 || fabs(sy-1) > 1e-10) {
		SDL_Surface *scaled = zoomSurface(src_surf, sx, sy, SMOOTHING_OFF);
		if (!scaled) return -1;

		/* Keep the same transparency / alpha parameters (SDL_gfx bug,
	 report submitted to the author: SDL_gfx adds transparency to
	 non-transparent surfaces) */
		Uint8 r, g, b, a;
		Uint32 colorkey = 0;
		int colorkey_enabled = (SDL_GetColorKey(src_surf, &colorkey) != -1);
		SDL_GetRGBA(colorkey, src_surf->format, &r, &g, &b, &a);

		SDL_SetColorKey(scaled, colorkey_enabled,
				SDL_MapRGBA(scaled->format, r, g, b, a));
		/* Don't mess with alpha transparency, though: */
		/* int alpha_flag = src->flags & SDL_SRCALPHA; */
		/* int alpha = src->format->alpha; */
		/* SDL_SetAlpha(scaled, alpha_flag, alpha); */

		src_rect.x = (int) round(src_rect.x * sx);
		src_rect.y = (int) round(src_rect.y * sy);
		src_rect.w = (int) round(src_rect.w * sx);
		src_rect.h = (int) round(src_rect.h * sy);
		retval = SDL_BlitSurface(scaled, &src_rect, dst_surf, dst_rect);
		SDL_FreeSurface(scaled);
	} else {
		/* No scaling */
		retval = ps5_blit_packed_alpha(src_surf, &src_rect, dst_surf, dst_rect);
	}
	return retval;
}

int IOGfxSurfaceSW::blitStretch(IOGfxSurface* src, const SDL_Rect* srcrect, SDL_Rect* dstrect) {
	if (src == NULL)
		return SDL_SetError("IOGfxSurfaceSW::blitStretch: passed a NULL surface");
	SDL_Surface* src_sdl = dynamic_cast<IOGfxSurfaceSW*>(src)->image;
	HD(draw(src, srcrect, dstrect, true, false);)
	return gfx_blit_stretch(src_sdl, srcrect, image, dstrect);
}

/**
 * Temporary disable src's transparency and blit it to dst
 */
int gfx_blit_nocolorkey(SDL_Surface *src, const SDL_Rect *src_rect,
		SDL_Surface *dst, SDL_Rect *dst_rect) {
	int retval = -1;
	if (src == NULL) {
		log_error("attempting to blit a NULL surface");
		return retval;
	}

	Uint32 colorkey = 0;
	SDL_BlendMode blendmode;
	Uint32 rle_flags = src->flags & SDL_RLEACCEL;
	int has_colorkey = (SDL_GetColorKey(src, &colorkey) != -1);
	SDL_GetSurfaceBlendMode(src, &blendmode);

	if (has_colorkey)
		SDL_SetColorKey(src, SDL_FALSE, 0);
	SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
	retval = SDL_BlitSurface(src, src_rect, dst, dst_rect);

	SDL_SetSurfaceBlendMode(src, blendmode);
	if (has_colorkey)
		SDL_SetColorKey(src, SDL_TRUE, colorkey);
	if (rle_flags)
		SDL_SetSurfaceRLE(src, 1);

	return retval;
}

int IOGfxSurfaceSW::blitNoColorKey(IOGfxSurface* src, const SDL_Rect* srcrect, SDL_Rect* dstrect) {
	if (src == NULL)
		return SDL_SetError("IOGfxSurfaceSW::blitNoColorKey: passed a NULL surface");
	SDL_Surface* src_sdl = dynamic_cast<IOGfxSurfaceSW*>(src)->image;
	HD(draw(src, srcrect, dstrect, false, true);)
	return gfx_blit_nocolorkey(src_sdl, srcrect, image, dstrect);
}

SDL_Surface* IOGfxSurfaceSW::screenshot() {
	return SDL_ConvertSurface(image, image->format, 0);
}

unsigned int IOGfxSurfaceSW::getMemUsage() {
	// TODO: take RLE and metadata into account
	return image->h * image->pitch;
}
