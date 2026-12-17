// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>

struct Ps5MenuPointerStep {
    int x,y,direction;
};
// A classic scripted title uses a screen-space pointer, not a walking
// player. Resolve opposing directions, initialize each axis independently,
// normalize diagonals and clip to the entire 640x480 logical client area.
inline Ps5MenuPointerStep ps5_menu_pointer_step(int x,int y,int speed,
        bool left,bool right,bool up,bool down) {
    const int dx=int(right)-int(left),dy=int(down)-int(up);
    int step=std::max(0,std::min(speed,49));
    if(step&&dx&&dy)step=std::max(1,step-step/3);
    int dir=0;
    if(dx||dy)dir=5+dx-dy*3;
    const auto nx=std::int64_t(x)+dx*step,ny=std::int64_t(y)+dy*step;
    return {static_cast<int>(std::max<std::int64_t>(0,std::min<std::int64_t>(639,nx))),
            static_cast<int>(std::max<std::int64_t>(0,std::min<std::int64_t>(479,ny))),dir};
}
