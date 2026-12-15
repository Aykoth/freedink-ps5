// Independently implemented high-color packed-sprite support for FreeDink PS5.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "packed_sprite_alpha.h"
#include <algorithm>
#include <cstdlib>

static char packed_alpha_tag;

SDL_Surface *ps5_prepare_packed_alpha(SDL_Surface *image, bool black, bool leftalign)
{
    if (!image || image->format->BitsPerPixel != 32) {
        SDL_SetError("Expected a 32-bit packed sprite");
        return nullptr;
    }
    SDL_Surface *rgba = SDL_ConvertSurfaceFormat(image, SDL_PIXELFORMAT_RGBA32, 0);
    if (!rgba) return nullptr;
    if (SDL_LockSurface(rgba) != 0) {
        SDL_FreeSurface(rgba);
        return nullptr;
    }
    // In a classic packed sprite opaque white (or black for BLACK) is
    // transparent, unless LEFTALIGN requests an opaque sprite. Preserve
    // explicit partial alpha, including HD's translucent black background.
    const Uint8 key = black ? 0 : 255;
    if (!leftalign) {
        for (int y = 0; y < rgba->h; ++y) {
            Uint8 *p = static_cast<Uint8 *>(rgba->pixels) + y * rgba->pitch;
            for (int x = 0; x < rgba->w; ++x, p += 4)
                if (p[3] == 255 && p[0] == key && p[1] == key && p[2] == key)
                    p[3] = 0;
        }
    }
    SDL_UnlockSurface(rgba);
    if (SDL_SetSurfaceBlendMode(rgba, SDL_BLENDMODE_BLEND) != 0) {
        SDL_FreeSurface(rgba);
        return nullptr;
    }
    rgba->userdata = &packed_alpha_tag;
    return rgba;
}

struct BlendCacheEntry {
    Uint64 key;  // zero denotes an empty entry
    Uint8 index;
};

int ps5_blit_packed_alpha(SDL_Surface *src, const SDL_Rect *srcrect,
                          SDL_Surface *dst, SDL_Rect *dstrect)
{
    if (!src || !dst || src->userdata != &packed_alpha_tag ||
        src->format->format != SDL_PIXELFORMAT_RGBA32 ||
        dst->format->format != SDL_PIXELFORMAT_INDEX8)
        return SDL_BlitSurface(src, srcrect, dst, dstrect);

    // Use wide coordinates for clipping before forming pixel pointers.
    Sint64 sx = srcrect ? srcrect->x : 0, sy = srcrect ? srcrect->y : 0;
    Sint64 w = srcrect ? srcrect->w : src->w, h = srcrect ? srcrect->h : src->h;
    Sint64 dx = dstrect ? dstrect->x : 0, dy = dstrect ? dstrect->y : 0;
    const SDL_Rect &clip = dst->clip_rect;
    if (sx < 0) { dx -= sx; w += sx; sx = 0; }
    if (sy < 0) { dy -= sy; h += sy; sy = 0; }
    w = std::min(w, Sint64(src->w) - sx);
    h = std::min(h, Sint64(src->h) - sy);
    if (dx < clip.x) { Sint64 n = clip.x - dx; sx += n; w -= n; dx += n; }
    if (dy < clip.y) { Sint64 n = clip.y - dy; sy += n; h -= n; dy += n; }
    w = std::min(w, Sint64(clip.x) + clip.w - dx);
    h = std::min(h, Sint64(clip.y) + clip.h - dy);
    if (w <= 0 || h <= 0) {
        if (dstrect) dstrect->w = dstrect->h = 0;
        return 0;
    }
    if (SDL_LockSurface(src) != 0) return -1;
    if (SDL_LockSurface(dst) != 0) { SDL_UnlockSurface(src); return -1; }

    // Palette lookup is comparatively expensive. Cache source RGBA and
    // destination palette index for this blit only, so palette changes never
    // reuse stale mappings. Opaque pixels do not depend on the destination.
    const unsigned cache_count = 2048;
    BlendCacheEntry *cache = static_cast<BlendCacheEntry *>(
        std::calloc(cache_count, sizeof(BlendCacheEntry)));
    SDL_Palette *palette = dst->format->palette;
    for (Sint64 y = 0; y < h; ++y) {
        const Uint8 *s = static_cast<const Uint8 *>(src->pixels) +
            (sy + y) * src->pitch + sx * 4;
        Uint8 *d = static_cast<Uint8 *>(dst->pixels) +
            (dy + y) * dst->pitch + dx;
        for (Sint64 x = 0; x < w; ++x, s += 4, ++d) {
            const unsigned a = s[3];
            if (!a) continue; // zero alpha must preserve the exact index
            const Uint64 key = 1 + (Uint64(s[0]) | (Uint64(s[1]) << 8) |
                (Uint64(s[2]) << 16) | (Uint64(a) << 24) |
                (Uint64(a == 255 ? 0 : *d) << 32));
            BlendCacheEntry *entry = cache ?
                cache + ((key * UINT64_C(11400714819323198485)) >> 53) : nullptr;
            if (entry && entry->key == key) { *d = entry->index; continue; }
            unsigned r = s[0], g = s[1], b = s[2];
            if (a < 255 && *d < palette->ncolors) {
                const SDL_Color &bg = palette->colors[*d];
                r = (r*a + bg.r*(255-a) + 127)/255;
                g = (g*a + bg.g*(255-a) + 127)/255;
                b = (b*a + bg.b*(255-a) + 127)/255;
            }
            const Uint8 mapped = static_cast<Uint8>(SDL_MapRGB(dst->format, r, g, b));
            *d = mapped;
            if (entry) { entry->key = key; entry->index = mapped; }
        }
    }
    std::free(cache);
    SDL_UnlockSurface(dst);
    SDL_UnlockSurface(src);
    if (dstrect) *dstrect = {int(dx), int(dy), int(w), int(h)};
    return 0;
}
