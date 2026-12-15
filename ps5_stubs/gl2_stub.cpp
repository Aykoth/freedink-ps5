#include "IOGfxDisplayGL2.h"
#include <stddef.h>

IOGfxDisplayGL2::IOGfxDisplayGL2(int w, int h, bool truecolor, Uint32 flags)
    : IOGfxDisplay(w, h, truecolor, flags) {}
IOGfxDisplayGL2::~IOGfxDisplayGL2() {}
bool IOGfxDisplayGL2::open() { return false; }
void IOGfxDisplayGL2::close() {}
void IOGfxDisplayGL2::logDisplayInfo() {}
void IOGfxDisplayGL2::clear() {}
void IOGfxDisplayGL2::flip(IOGfxSurface* backbuffer, SDL_Rect* dstrect, bool interpolation, bool hw_flip) {}
void IOGfxDisplayGL2::onSizeChange(int w, int h) {}
SDL_Surface* IOGfxDisplayGL2::screenshot(SDL_Rect* rect) { return NULL; }
IOGfxSurface* IOGfxDisplayGL2::upload(SDL_Surface* surf) { return NULL; }
IOGfxSurface* IOGfxDisplayGL2::allocBuffer(int surfW, int surfH) { return NULL; }
void IOGfxDisplayGL2::updatePalette() {}
