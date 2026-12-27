#include "../data_root.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_HD_INTERFACE
#include "hd_controller.h"
#include "input.h"
#include "paths.h"
#include "log.h"
#include <cstdio>
#include <cstring>

namespace {
const char *default_path() { return FD_DATA_PATH("/controller-settings-v1.cfg"); }
const int actions[HD_CONTROLLER_ROWS] = {
    ACTION_ATTACK, ACTION_MAGIC, ACTION_TALK, ACTION_INVENTORY, ACTION_MAP
};
struct Profile {
    unsigned char button[HD_CONTROLLER_ROWS];
};
const Profile factory = {{0,1,2,3,4}};
Profile profile = factory;
bool configured = false;

bool valid(const Profile &p) {
    unsigned seen=0;
    for (unsigned b : p.button) {
        if (b >= HD_CONTROLLER_ROWS || (seen & (1u << b))) return false;
        seen |= 1u << b;
    }
    return true;
}

bool persist(const Profile &p, const char *path) {
    if (!valid(p)) return false;
    if (!path) path=default_path();
    char temp[512];
    int n=snprintf(temp,sizeof(temp),"%s.tmp",path);
    if (n<0 || size_t(n)>=sizeof(temp)) return false;
    unsigned char data[4+HD_CONTROLLER_ROWS]={'F','D','C','1'};
    memcpy(data+4,p.button,HD_CONTROLLER_ROWS);
    FILE *f=fopen(temp,"wb");
    if (!f) return false;
    bool ok=fwrite(data,1,sizeof(data),f)==sizeof(data);
    if (fclose(f)!=0) ok=false;
    if (ok && rename(temp,path)==0) return true;
    remove(temp);
    return false;
}

bool commit(const Profile &p, const char *path) {
    if (!persist(p,path)) return false;
    profile=p;
    configured=true;
    hd_controller_apply();
    return true;
}
}

bool hd_base_campaign() {
    const char *dir=paths_getdmoddir();
    return dir && !strcmp(dir,FD_DATA_PATH("/dink"));
}

void hd_controller_apply() {
    // The user profile takes precedence over older saved base-game maps,
    // without rewriting or changing the shape of existing save files.
    // Leave other campaigns and their DinkC set_button() mappings alone.
    if (!configured || !hd_base_campaign()) return;
    for (int i=0;i<HD_CONTROLLER_ROWS;++i)
        input_set_button_action(profile.button[i],actions[i]);
    // Preserve the legacy secondary map input; raw 4 is the physical touchpad.
    input_set_button_action(5,ACTION_MAP);
    input_set_button_action(6,ACTION_MENU);
}

int hd_controller_button(int row) {
    return row>=0 && row<HD_CONTROLLER_ROWS ? profile.button[row] : -1;
}

void hd_controller_load(const char *path) {
    profile=factory;
    configured=false;
    FILE *f=fopen(path?path:default_path(),"rb");
    if (!f) return;
    unsigned char data[5+HD_CONTROLLER_ROWS]={};
    size_t n=fread(data,1,sizeof(data),f);
    bool ok=n==4+HD_CONTROLLER_ROWS && !ferror(f) && !memcmp(data,"FDC1",4);
    fclose(f);
    Profile candidate;
    memcpy(candidate.button,data+4,HD_CONTROLLER_ROWS);
    if (!ok || !valid(candidate)) {
        log_error("Invalid controller settings; preserving legacy mappings");
        return;
    }
    profile=candidate;
    configured=true;
    hd_controller_apply();
}

bool hd_controller_assign(int raw, int action, const char *path) {
    if (raw<0 || raw>=HD_CONTROLLER_ROWS) return false;
    int row=0;
    for (;row<HD_CONTROLLER_ROWS;++row) if (actions[row]==action) break;
    if (row==HD_CONTROLLER_ROWS) return false;
    Profile next=profile;
    // When entering through the old pause-menu mapper, retain an existing
    // conflict-free legacy save's settings if no profile has been saved yet.
    if (!configured) {
        Profile legacy={{255,255,255,255,255}};
        for (int b=0;b<HD_CONTROLLER_ROWS;++b) {
            int a=input_get_button_action(b);
            if (b==4 && a==ACTION_NOOP) a=ACTION_MAP;
            for (int i=0;i<HD_CONTROLLER_ROWS;++i)
                if (actions[i]==a) legacy.button[i]=b;
        }
        if (valid(legacy)) next=legacy;
    }
    const int old=next.button[row];
    for (int i=0;i<HD_CONTROLLER_ROWS;++i)
        if (next.button[i]==raw) {next.button[i]=old;break;}
    next.button[row]=raw;
    return commit(next,path);
}

bool hd_controller_assign_row(int row, int raw, const char *path) {
    if (row<0 || row>=HD_CONTROLLER_ROWS || raw<0 || raw>=HD_CONTROLLER_ROWS)
        return false;
    // The title UI is showing the profile, so swap the displayed assignments.
    Profile next=profile;
    const int old=next.button[row];
    for (int i=0;i<HD_CONTROLLER_ROWS;++i)
        if (next.button[i]==raw) {next.button[i]=old;break;}
    next.button[row]=raw;
    return commit(next,path);
}

void HdGamepadCapture::begin(int action_row) {
    row=(action_row>=0 && action_row<HD_CONTROLLER_ROWS)?action_row:-1;
    waiting_release=active();
}

void HdGamepadCapture::cancel() {
    row=-1;
    waiting_release=false;
}

HdCaptureResult HdGamepadCapture::update(uint32_t held, uint32_t pressed,
                                        bool keyboard_cancel, const char *path) {
    if (!active()) return HdCaptureResult::Waiting;
    if (keyboard_cancel || (pressed & (1u<<6))) {
        cancel();
        return HdCaptureResult::Cancelled;
    }
    if (waiting_release) {
        if (!held) waiting_release=false;
        return HdCaptureResult::Waiting;
    }
    if (!pressed) return HdCaptureResult::Waiting;
    // Accept exactly one new supported physical button. A chord, shoulder,
    // or directional button is not a binding; wait until it is released.
    const uint32_t allowed=(1u<<HD_CONTROLLER_ROWS)-1;
    if ((held & ~allowed) || (pressed & ~allowed) ||
        (held & (held-1)) || (pressed & (pressed-1))) {
        waiting_release=true;
        return HdCaptureResult::Rejected;
    }
    int raw=0;
    while(raw<HD_CONTROLLER_ROWS && !(pressed & (1u<<raw))) ++raw;
    if(raw==HD_CONTROLLER_ROWS) return HdCaptureResult::Rejected;
    const bool ok=hd_controller_assign_row(row,raw,path);
    cancel();
    return ok?HdCaptureResult::Assigned:HdCaptureResult::SaveFailed;
}

bool hd_controller_restore(const char *path) {
    return commit(factory,path);
}
#endif
