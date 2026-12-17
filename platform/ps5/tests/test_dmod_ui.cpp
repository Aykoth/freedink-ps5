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
    DmodInstallSelection selection;
    assert(selection.action(true)==DmodInstallAction::Play);
    selection.move(1,true);assert(selection.action(true)==DmodInstallAction::Delete);
    selection.ask_delete();assert(selection.action(true)==DmodInstallAction::Keep);
    selection.move(1,true);assert(selection.action(true)==DmodInstallAction::ConfirmDelete);
    selection.reset();assert(selection.action(false)==DmodInstallAction::Play);
    selection.move(1,false);assert(selection.action(false)==DmodInstallAction::Back);
    selection.move(1,false);assert(selection.action(false)==DmodInstallAction::Play);
    std::cout<<"D-Mod scrollbar tests passed\n";
}
