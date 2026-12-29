// SPDX-License-Identifier: GPL-3.0-or-later
// Reader for the single-level RGBA textures and bitmap fonts staged by Setup.
#include "hd_resources.h"
#include <zlib.h>
#include "SDL_image.h"

namespace hd {
namespace {
const unsigned limit = 8 * 1024 * 1024;
unsigned u16(const Uint8 *p) { return p[0] | unsigned(p[1]) << 8; }
int s16(const Uint8 *p) { return int(u16(p) ^ 32768) - 32768; }
unsigned u32(const Uint8 *p) { return u16(p) | (u16(p + 2) << 16); }

struct Pack {
    Uint8 *bytes = nullptr;
    unsigned size = 0;
    ~Pack() { SDL_free(bytes); }

    bool load(const char *path) {
        SDL_RWops *file = SDL_RWFromFile(path, "rb");
        if (!file) return false;
        Sint64 n = SDL_RWsize(file);
        Uint8 header[32];
        bool valid = n > 32 && n <= limit &&
            SDL_RWread(file, header, 1, 32) == 32 &&
            !SDL_memcmp(header, "RTPACK\0", 8) &&
            u32(header + 8) == n - 32 && header[16] == 1;
        if (valid) {
            size = u32(header + 12);
            valid = size > 8 && size <= limit;
        }
        unsigned packed = valid ? unsigned(n - 32) : 0;
        Uint8 *input = valid ? static_cast<Uint8 *>(SDL_malloc(packed)) : nullptr;
        valid = input && SDL_RWread(file, input, 1, packed) == packed;
        SDL_RWclose(file);
        if (valid) {
            // Allow one extra byte to detect overlong streams without trusting the header.
            bytes = static_cast<Uint8 *>(SDL_malloc(size + 1));
            z_stream stream = {};
            stream.next_in = input;
            stream.avail_in = packed;
            stream.next_out = bytes;
            stream.avail_out = size + 1;
            valid = bytes && inflateInit(&stream) == Z_OK;
            if (valid) {
                valid = inflate(&stream, Z_FINISH) == Z_STREAM_END &&
                        stream.total_out == size && !stream.avail_in;
                inflateEnd(&stream);
            }
        }
        SDL_free(input);
        return valid;
    }
};

SDL_Surface *rgba(const Uint8 *p, unsigned n, bool straight_alpha = false) {
    if (n < 124 || SDL_memcmp(p, "RTTXTR\0", 8)) return nullptr;
    unsigned h = u32(p+8), w = u32(p+12), oh = u32(p+20), ow = u32(p+24);
    if (!ow || !oh || ow > w || oh > h || h > 2048 || w > 2048 ||
        u32(p+16) != 5121 || u32(p+28) != 1 || u32(p+32) != 1 ||
        u32(p+100) != h || u32(p+104) != w || u32(p+108) != n-124 ||
        w*h*4 != n-124 || u32(p+112) != 0) return nullptr;

    SDL_Surface *out = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_RGBA32);
    if (!out) return nullptr;
    // Stored bottom-up with power-of-two padding. SDL blends straight alpha.
    for (unsigned y = 0; y < oh; ++y) {
        const Uint8 *src = p + 124 + (h - 1 - y) * w * 4;
        Uint8 *dst = static_cast<Uint8 *>(out->pixels) + y * out->pitch;
        for (unsigned x = 0; x < ow; ++x, src += 4, dst += 4) {
            unsigned a = dst[3] = src[3];
            for (int c = 0; c < 3; ++c) {
                unsigned value = straight_alpha ? src[c] : a ? (src[c] * 255u + a/2) / a : 0;
                dst[c] = value > 255 ? 255 : value;
            }
        }
    }
    SDL_SetSurfaceBlendMode(out, SDL_BLENDMODE_BLEND);
    return out;
}
}

// JPEG-backed title background. Restrict dimensions before invoking the decoder.
static SDL_Surface *jpeg(const Uint8 *p, unsigned n) {
    if (n < 128 || SDL_memcmp(p, "RTTXTR\0", 8) ||
        u32(p+16) != 20000000 || u32(p+32) != 1 ||
        u32(p+108) != n-124 || u32(p+112) != 0) return nullptr;
    unsigned h=u32(p+8), w=u32(p+12), oh=u32(p+20), ow=u32(p+24);
    if (!ow || !oh || ow>w || oh>h || w>2048 || h>2048 ||
        u32(p+100)!=h || u32(p+104)!=w) return nullptr;
    // Read baseline JPEG frame dimensions without allocating decoded pixels.
    unsigned i=126;
    bool frame=false;
    if (p[124]!=255 || p[125]!=216) return nullptr;
    while (i+4<=n && p[i]==255) {
        while (i<n && p[i]==255) ++i;
        if (i>=n) return nullptr;
        unsigned marker=p[i++];
        if (marker==218 || marker==217 || i+2>n) break;
        unsigned len=(unsigned(p[i])<<8)|p[i+1];
        if (len<2 || len>n-i) return nullptr;
        if (marker==192 || marker==194) {
            if (len<8 || ((unsigned(p[i+3])<<8)|p[i+4])!=h ||
                ((unsigned(p[i+5])<<8)|p[i+6])!=w) return nullptr;
            frame=true; break;
        }
        i+=len;
    }
    if (!frame) return nullptr;
    SDL_RWops *rw=SDL_RWFromConstMem(p+124,n-124);
    if (!rw) return nullptr;
    SDL_Surface *decoded=IMG_LoadJPG_RW(rw);
    SDL_RWclose(rw);
    if (!decoded) return nullptr;
    SDL_Surface *out=nullptr;
    if (decoded->w==int(w) && decoded->h==int(h)) {
        out=SDL_CreateRGBSurfaceWithFormat(0,ow,oh,32,SDL_PIXELFORMAT_RGBA32);
        SDL_Rect crop={0,0,int(ow),int(oh)};
        if (out && SDL_BlitSurface(decoded,&crop,out,nullptr)<0) {
            SDL_FreeSurface(out); out=nullptr;
        }
    }
    SDL_FreeSurface(decoded);
    return out;
}

SDL_Surface *texture(const char *path, bool straight_alpha) {
    Pack pack;
    if (!pack.load(path)) return nullptr;
    return pack.size>=124 && u32(pack.bytes+16)==20000000
        ? jpeg(pack.bytes,pack.size) : rgba(pack.bytes,pack.size,straight_alpha);
}

bool font(const char *path, Font &out) {
    Pack pack;
    if (out.atlas || !pack.load(path) || pack.size < 152 ||
        SDL_memcmp(pack.bytes, "RTFONT\0", 8)) return false;
    const Uint8 *p = pack.bytes;
    unsigned first = u16(p+18), end = u16(p+20);
    unsigned colors = u16(p+24), pairs = u16(p+26);
    if (first != 32 || end < 127 || end > 256 || colors > 256 || pairs > 4096)
        return false;
    unsigned table = 152 + (end - first) * 32;
    unsigned image = table + pairs * 6 + colors * 8;
    if (image >= pack.size) return false;

    out = {};
    out.line = u16(p+12);
    out.space = u16(p+22);
    if (out.line < 1 || out.line > 128 || out.space < 1 || out.space > 128)
        return false;
    SDL_Surface *atlas = rgba(p+image, pack.size-image);
    if (!atlas) return false;
    for (unsigned c = first; c < end; ++c) {
        const Uint8 *g = p + 152 + (c-first)*32;
        Glyph &glyph = out.glyph[c];
        SDL_Rect &r = glyph.source;
        r = {int(u16(g)), int(u16(g+2)), int(u16(g+4)), int(u16(g+6))};
        glyph.dx = s16(g+8);
        glyph.dy = s16(g+10);
        glyph.advance = u16(g+28);
        if (r.x+r.w > atlas->w || r.y+r.h > atlas->h || r.w > 256 || r.h > 256 ||
            SDL_abs(glyph.dx) > 128 || SDL_abs(glyph.dy) > 128 || glyph.advance > 256) {
            SDL_FreeSurface(atlas);
            return false;
        }
    }
    for (unsigned i = 0; i < pairs; ++i) {
        const Uint8 *k = p + table + i*6;
        unsigned a = u16(k), b = u16(k+2);
        int adjust = int(k[4] ^ 128) - 128;
        if (a >= 32 && a <= 126 && b >= 32 && b <= 126)
            out.kern[a-32][b-32] = adjust;
    }
    out.atlas = atlas;
    return true;
}

void (*letter_drawn)(const Font &, unsigned, SDL_Surface *, int, int);

int Font::text(const char *label, SDL_Surface *target, int x, int y) const {
    if (!atlas || !label) return -1;
    int advance = 0, prev = 0;
    for (const unsigned char *s = reinterpret_cast<const unsigned char *>(label); *s; ++s) {
        unsigned c = *s;
        if (c < 32 || c > 126 || c == 96 || advance > 4096) return -1;
        if (prev) advance += kern[prev-32][c-32];
        prev = c;
        if (c == ' ') {
            advance += space;
            continue;
        }
        const Glyph &g = glyph[c];
        if (advance < 0 || !g.advance || !g.source.w || !g.source.h) return -1;
        if (target) {
            SDL_Rect dst = {x + advance + g.dx, y + g.dy, g.source.w, g.source.h};
            if (dst.x < 0 || dst.y < 0 || dst.x+dst.w > target->w || dst.y+dst.h > target->h ||
                SDL_BlitSurface(atlas, &g.source, target, &dst) < 0) return -1;
            if (letter_drawn) letter_drawn(*this, c, target, x + advance, y);
        }
        advance += g.advance;
    }
    return advance;
}
}
