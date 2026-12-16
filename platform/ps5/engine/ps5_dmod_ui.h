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

// The destructive choice is always a separate confirmation screen with
// Keep File selected by default, regardless of the previous row.
enum class DmodInstallAction { Play, Delete, Back, Keep, ConfirmDelete };
struct DmodInstallSelection {
    int row=0;
    bool confirmation=false;
    void reset(){row=0;confirmation=false;}
    void ask_delete(){row=0;confirmation=true;}
    void move(int direction,bool has_file) {
        const int count=confirmation?2:(has_file?3:2);
        row=(row+direction+count)%count;
    }
    DmodInstallAction action(bool has_file) const {
        if(confirmation)return row==0?DmodInstallAction::Keep:DmodInstallAction::ConfirmDelete;
        if(row==0)return DmodInstallAction::Play;
        if(has_file&&row==1)return DmodInstallAction::Delete;
        return DmodInstallAction::Back;
    }
};
