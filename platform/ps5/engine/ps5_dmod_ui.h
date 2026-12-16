// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>

// Scrollbar geometry in logical screen pixels. Return false for a short list.
inline bool dmod_scrollbar(int count,int visible,int top,int height,int&offset,int&thumb) {
    if(count<=visible||visible<=0||height<=0)return false;
    const int last=count-visible;
    if(top<0)top=0;
    if(top>last)top=last;
    thumb=static_cast<int>(std::int64_t(height)*visible/count);
    if(thumb<18)thumb=height<18?height:18;
    offset=static_cast<int>(std::int64_t(height-thumb)*top/last);
    return true;
}

// A query is not itself a requirement. Only report a possible compatibility
// issue if an add-on immediately ends its title after a negative query.
struct DmodTitleExitProbe {
    bool checked=false;
    std::uint32_t tick=0;
    void reset(){checked=false;tick=0;}
    void note(std::uint32_t now){checked=true;tick=now;}
    bool recent(std::uint32_t now)const{return checked&&std::uint32_t(now-tick)<=30000u;}
};
