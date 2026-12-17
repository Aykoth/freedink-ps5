// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <cstdio>
#include <string>
#include <sys/stat.h>

// A single namespace for all save access, selected once per campaign launch.
// No fallback from a D-Mod to base campaign saves.
class Ps5SaveScope {
public:
    bool configure(const char *data_root,const char *game_directory);
    void clear();
    bool is_base() const { return base_; }
    bool ready() const { return !directory_.empty(); }
    const std::string &directory() const { return directory_; }

    FILE *fopen_slot(int slot,const char *mode) const;
    bool read_slot(int slot,void *buffer,size_t capacity,size_t &length) const;
    bool write_slot(int slot,const void *buffer,size_t length) const;
    bool stat_slot(int slot,struct stat &info) const;

private:
    bool slot_path(int slot,bool create,std::string &path) const;
    std::string root_;
    std::string directory_;
    bool base_=false;
};

// The native engine and all script save operations share this instance.
extern Ps5SaveScope ps5_save_scope;
