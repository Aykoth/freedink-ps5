// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef FREEDINK_HD_INTERFACE
#include "../data_root.h"
#include "quest_keys.h"
#include "SDL.h"
#include "hd_controller.h"
#include "input.h"
#include "io_util.h"
#include "log.h"
#include "paths.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <stddef.h>
#include <strings.h>
#include <unistd.h>
#include <cctype>

namespace {
std::vector<QuestKey> keys;
std::string quest, home;      // the folder keys belongs to, as given and without a slash at the end
int soon = 0;
Uint32 soon_until = 0;

void add(const char *name) {
    int n = 0, used = 0;
    char ext = 0;
    if (!strncasecmp(name, "key-", 4) && sscanf(name + 4, "%d.%c%n", &n, &ext, &used) == 2 && n > 0 && n < 256) used += 4;
    else if (!strncasecmp(name, "button", 6) && sscanf(name + 6, "%d.%c%n", &n, &ext, &used) == 2 && n >= 7 && n <= 10) { n += 1000; used += 6; }
    else return;
    if (!strchr("cCdD", ext) || name[used]) return;
    for (const auto &k : keys) if (k.code == n) return;    // both .c and .d
    keys.push_back({n, 0});
}
void list(const std::string &folder) {
    // The console's libc directory functions are not usable; see io_util.cpp.
    const int fd = open(folder.c_str(), O_RDONLY | O_DIRECTORY);
    if (fd < 0) return;
    alignas(16384) static char buffer[65536];
    long base = 0;
    for (;;) {
        const int n = getdirentries(fd, buffer, sizeof buffer, &base);
        if (n <= 0 || n > (int)sizeof buffer) break;
        const size_t head = offsetof(struct dirent, d_name);
        for (size_t pos = 0; pos + head + 1 <= (size_t)n;) {
            const auto *e = reinterpret_cast<const struct dirent *>(buffer + pos);
            const size_t rec = e->d_reclen;
            if (rec < head + 1 || rec > (size_t)n - pos) break;
            if (memchr(e->d_name, 0, rec - head)) add(e->d_name);
            pos += rec;
        }
    }
    close(fd);
}
std::string settings() {
    const std::string id = home.substr(home.rfind('/') + 1);
    if (id.empty() || id.size() > 100 || id[0] == '.') return "";
    for (unsigned char c : id) if (!isalnum(c) && c != '-' && c != '_' && c != '.') return "";
    return std::string(FD_DATA_PATH("/buttons-")) + id + ".cfg";
}
void read() {
    FILE *f = fopen(settings().c_str(), "rb");
    if (!f) return;
    std::vector<QuestKey> next = keys;
    for (auto &k : next) k.button = 0;
    char magic[8] = "", line[40];
    bool ok = fgets(magic, sizeof magic, f) && !strcmp(magic, "FDK1\n");
    int code, button;
    unsigned seen = 0;
    while (ok && fgets(line, sizeof line, f) && sscanf(line, "%d %d", &code, &button) == 2) {
        if (button < 1 || button >= QUEST_BUTTONS || (seen & 1u << button)) ok = false;
        seen |= 1u << button;
        for (auto &k : next) if (k.code == code) k.button = button;
    }
    fclose(f);
    if (ok) keys = next; else log_error("Invalid add-on button settings; using the usual ones");
}
bool store() {
    const std::string path = settings(), temp = path + ".tmp";
    FILE *f = path.empty() ? nullptr : fopen(temp.c_str(), "wb");
    if (!f) return false;
    bool ok = fputs("FDK1\n", f) >= 0;
    for (const auto &k : keys) if (k.button && fprintf(f, "%d %d\n", k.code, k.button) < 0) ok = false;
    if (fclose(f)) ok = false;
    if (ok && rename(temp.c_str(), path.c_str()) == 0) return true;
    remove(temp.c_str());
    return false;
}
}

const std::vector<QuestKey> &quest_keys() {
    const char *folder = paths_getdmoddir();
    if (!folder) folder = "";
    if (quest == folder) return keys;
    quest = folder;
    home = quest;
    while (home.size() > 1 && home.back() == '/') home.pop_back();
    keys.clear(); soon = 0;
    if (*folder && !hd_base_campaign()) {
        std::string story = home + "/story";
        story.push_back(0);
        ciconvert(&story[0]);
        story.pop_back();
        list(story);
        std::sort(keys.begin(), keys.end(), [](const QuestKey &a, const QuestKey &b) { return a.code < b.code; });
        for (size_t i = 0; i < keys.size() && i + 1 < QUEST_BUTTONS; i++) keys[i].button = int(i) + 1;
        if (!keys.empty()) read();
        log_info("add-on buttons: %d keys", (int)keys.size());
    }
    return keys;
}
std::string quest_key_name(int code) {
    if ((code >= 'A' && code <= 'Z') || (code >= '0' && code <= '9')) return std::string("Key ") + char(code);
    if (code >= 112 && code <= 123) return "Key F" + std::to_string(code - 111);
    if (code >= 1007) return "Button " + std::to_string(code - 1000);
    switch (code) {
        case 8: return "Backspace"; case 32: return "Space"; case 33: return "Page Up"; case 34: return "Page Down";
        case 35: return "End"; case 36: return "Home"; case 45: return "Insert"; case 46: return "Delete";
        case 59: case 186: return "Key ;"; case 188: return "Key ,"; case 190: return "Key ."; case 191: return "Key /";
    }
    return "Key no. " + std::to_string(code);
}
const char *quest_button_name(int button) {
    static const char *const names[QUEST_BUTTONS] = {"None", "L1", "R1", "L2", "R2"};
    return button >= 0 && button < QUEST_BUTTONS ? names[button] : "";
}
bool quest_key_turn(size_t index, int direction) {
    quest_keys();
    if (index >= keys.size()) return true;
    const int old = keys[index].button, now = (old + (direction < 0 ? QUEST_BUTTONS - 1 : 1)) % QUEST_BUTTONS;
    if (now) for (auto &k : keys) if (k.button == now) k.button = old;
    keys[index].button = now;
    return store();
}
void quest_key_soon(int code) { soon = code; soon_until = SDL_GetTicks() + 1500; }

int quest_key_down() {
    const auto &all = quest_keys();
    if (soon) {
        const int code = soon;
        soon = 0;
        if (!SDL_TICKS_PASSED(SDL_GetTicks(), soon_until)) return code;
    }
    if (all.empty()) return 0;
    // The triggers rest at the lowest value, or at 0 before they were ever touched.
    const bool down[QUEST_BUTTONS] = {false, (hd_physical_held >> 9 & 1) != 0, (hd_physical_held >> 10 & 1) != 0,
        joystick && jinfo && SDL_JoystickGetAxis(jinfo, 4) > 4000, joystick && jinfo && SDL_JoystickGetAxis(jinfo, 5) > 4000};
    for (const auto &k : all) if (k.button && down[k.button]) return k.code;
    return 0;
}
int quest_windows_code(int scancode, int keycode) {
    if (keycode >= SDLK_a && keycode <= SDLK_z) return 'A' + keycode - SDLK_a;
    if (keycode >= SDLK_0 && keycode <= SDLK_9) return keycode;
    if (scancode >= SDL_SCANCODE_F1 && scancode <= SDL_SCANCODE_F12) return 112 + scancode - SDL_SCANCODE_F1;
    switch (scancode) {
        case SDL_SCANCODE_BACKSPACE: return 8; case SDL_SCANCODE_PAGEUP: return 33; case SDL_SCANCODE_PAGEDOWN: return 34;
        case SDL_SCANCODE_END: return 35; case SDL_SCANCODE_HOME: return 36; case SDL_SCANCODE_INSERT: return 45;
        case SDL_SCANCODE_DELETE: return 46; case SDL_SCANCODE_COMMA: return 188; case SDL_SCANCODE_PERIOD: return 190;
        case SDL_SCANCODE_SLASH: return 191; case SDL_SCANCODE_SEMICOLON: return 186;
    }
    return 0;
}
#endif
