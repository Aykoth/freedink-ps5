// SPDX-License-Identifier: GPL-3.0-or-later
#include "../engine/hd_glow.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <vector>

static void reference(const std::uint8_t *src,int w,int h,int spitch,
                      std::uint8_t *dst,int dpitch) {
    for(int y=0;y<h+12;++y) for(int x=0;x<w+12;++x) {
        unsigned sum=0;
        for(int dy=-5;dy<=5;++dy) for(int dx=-5;dx<=5;++dx) {
            int sx=x-6+dx,sy=y-6+dy;
            if(sx>=0 && sy>=0 && sx<w && sy<h)
                sum+=src[sy*spitch+sx*4+3];
        }
        auto *d=dst+y*dpitch+x*4;
        d[0]=255; d[1]=177; d[2]=45; d[3]=sum/121;
    }
}
static void check(int w,int h,int pattern) {
    const int sp=w*4+8,dp=(w+12)*4+20;
    std::vector<std::uint8_t> src(sp*h,0xab);
    unsigned state=12345;
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        state=state*1664525u+1013904223u;
        src[y*sp+x*4+3]=pattern==0?0:pattern==1?255:state>>24;
    }
    std::vector<std::uint8_t> a(dp*(h+12),0xcd),b(a);
    std::vector<unsigned> columns(w,0);
    auto start=std::chrono::steady_clock::now();
    reference(src.data(),w,h,sp,a.data(),dp);
    auto mid=std::chrono::steady_clock::now();
    hd_glow_rgba(src.data(),w,h,sp,b.data(),dp,columns.data());
    auto end=std::chrono::steady_clock::now();
    assert(a==b); // includes padded row bytes
    if(w==640) {
        auto before=std::chrono::duration_cast<std::chrono::microseconds>(mid-start).count();
        auto after=std::chrono::duration_cast<std::chrono::microseconds>(end-mid).count();
        std::printf("640x128 reference %lld us, rolling %lld us\n",(long long)before,(long long)after);
    }
}
int main() {
    for(int pattern=0;pattern<3;++pattern) {
        check(1,1,pattern);check(1,27,pattern);check(27,1,pattern);
        check(10,10,pattern);check(11,12,pattern);check(12,11,pattern);
        check(19,37,pattern);check(213,41,pattern);check(640,128,pattern);
    }
    std::puts("PASS: 27 pixel-identical HD glow cases, including edge padding");
}
