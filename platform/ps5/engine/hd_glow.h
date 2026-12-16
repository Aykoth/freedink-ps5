// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef FREEDINK_PS5_HD_GLOW_H
#define FREEDINK_PS5_HD_GLOW_H

#include <cstddef>
#include <cstdint>

// Produce the existing 11x11 zero-padded alpha halo, using a rolling sum
// per source column and a rolling horizontal sum. The caller supplies
// w zeroed unsigned integers and an RGBA destination of (w+12)x(h+12).
// The integer division and original six-pixel centering are unchanged.
inline void hd_glow_rgba(const std::uint8_t *src,int w,int h,int spitch,
                         std::uint8_t *dst,int dpitch,unsigned *columns) {
    for (int y=0;y<h+12;++y) {
        const int enter=y-1, leave=y-12;
        for (int sx=0;sx<w;++sx) {
            if (enter>=0 && enter<h)
                columns[sx]+=src[std::size_t(enter)*spitch+sx*4+3];
            if (leave>=0 && leave<h)
                columns[sx]-=src[std::size_t(leave)*spitch+sx*4+3];
        }
        unsigned sum=0;
        for (int x=0;x<w+12;++x) {
            const int add=x-1, remove=x-12;
            if (add>=0 && add<w) sum+=columns[add];
            if (remove>=0 && remove<w) sum-=columns[remove];
            auto *d=dst+std::size_t(y)*dpitch+x*4;
            d[0]=255; d[1]=177; d[2]=45; d[3]=sum/121;
        }
    }
}
#endif
