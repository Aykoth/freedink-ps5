// SPDX-License-Identifier: GPL-3.0-or-later
#include "../engine/ps5_dmod_ui.h"
#include <cassert>
#include <iostream>
int main(){
    int offset=0,thumb=0;
    assert(!dmod_scrollbar(5,5,0,196,offset,thumb));
    assert(dmod_scrollbar(6,5,0,196,offset,thumb)&&offset==0&&thumb==163);
    assert(dmod_scrollbar(6,5,1,196,offset,thumb)&&offset+thumb==196);
    assert(dmod_scrollbar(396,5,0,196,offset,thumb)&&offset==0&&thumb==18);
    assert(dmod_scrollbar(396,5,196,196,offset,thumb)&&offset>0&&offset+thumb<196);
    assert(dmod_scrollbar(396,5,391,196,offset,thumb)&&offset+thumb==196);
    assert(dmod_scrollbar(396,5,999,196,offset,thumb)&&offset+thumb==196);
    DmodTitleExitProbe probe;
    assert(!probe.recent(100));
    probe.note(100);assert(probe.recent(100)&&probe.recent(30100)&&!probe.recent(30101));
    probe.note(0xfffffff0u);assert(probe.recent(10));
    probe.reset();assert(!probe.recent(10));
    std::cout<<"D-Mod scrollbar and compatibility notice tests passed\\n";
}
