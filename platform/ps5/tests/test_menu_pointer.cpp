// SPDX-License-Identifier: GPL-3.0-or-later
#include "../engine/ps5_menu_pointer.h"
#include <cassert>
#include <cstdio>
#include <limits>
int main(){
    auto p=ps5_menu_pointer_step(200,330,6,false,true,false,false);
    assert(p.x==206&&p.y==330&&p.direction==6);
    // Traverse all the way through the logical title, past the Start button.
    for(int i=0;i<100;++i)p=ps5_menu_pointer_step(p.x,p.y,6,false,true,false,false);
    assert(p.x==639&&p.y==330);
    for(int i=0;i<110;++i)p=ps5_menu_pointer_step(p.x,p.y,6,true,false,false,false);
    assert(p.x==0&&p.y==330);
    p=ps5_menu_pointer_step(200,330,6,false,false,true,false);
    assert(p.x==200&&p.y==324&&p.direction==8);
    p=ps5_menu_pointer_step(200,330,6,false,false,false,true);
    assert(p.x==200&&p.y==336&&p.direction==2);
    p=ps5_menu_pointer_step(200,330,6,false,true,true,false);
    assert(p.x==204&&p.y==326&&p.direction==9);
    p=ps5_menu_pointer_step(200,330,6,true,true,true,true);
    assert(p.x==200&&p.y==330&&p.direction==0);
    p=ps5_menu_pointer_step(200,330,0,false,true,false,false);
    assert(p.x==200&&p.y==330);
    p=ps5_menu_pointer_step(638,478,999,false,true,false,true);
    assert(p.x==639&&p.y==479);
    p=ps5_menu_pointer_step(std::numeric_limits<int>::max(),std::numeric_limits<int>::min(),49,false,true,true,false);
    assert(p.x==639&&p.y==0);
    puts("PASS: full-width title pointer, direction changes, diagonal movement, clipping, stationary and overflow cases");
}
