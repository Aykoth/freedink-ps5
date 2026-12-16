// SPDX-License-Identifier: GPL-3.0-or-later
#include "../online/dmod_store.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <unistd.h>
static bool exists(const std::string&p){return access(p.c_str(),F_OK)==0;}
static std::string content(const std::string&p){std::ifstream in(p);return {std::istreambuf_iterator<char>(in),{}};}
int main(int argc,char**argv) {
    assert(argc==2);
    const std::string root=argv[1];
    dmod::UninstallProgress progress;
    std::string retained,error;
    assert(!dmod::uninstall_managed(root,"dink",progress,retained,error));
    assert(!dmod::uninstall_managed(root,"../dink",progress,retained,error));
    assert(!dmod::uninstall_managed(root,"alias",progress,retained,error));
    assert(dmod::uninstall_managed(root,"clean",progress,retained,error));
    assert(retained.empty()&&error.empty()&&!exists(root+"/dmods/clean"));
    assert(progress.processed.load()==progress.total.load()&&progress.total.load()>0);
    assert(content(root+"/dmod-saves/installed/clean/save1.dat")=="keep-save");
    assert(content(root+"/dink/map.dat")=="base");
    assert(dmod::uninstall_managed(root,"changed",progress,retained,error));
    assert(!retained.empty()&&!exists(root+"/dmods/changed")&&error.empty());
    assert(content(retained+"/quest/custom-save.dat")=="custom");
    assert(content(retained+"/quest/graphics/modified.bmp")=="modified");
    assert(!exists(retained+"/quest/dink.dat"));
    assert(content(root+"/dmod-saves/installed/changed/save1.dat")=="keep-save");
    assert(content(root+"/outside")=="never-remove");
    struct stat info={};
    assert(lstat((retained+"/quest/graphics/other.bmp").c_str(),&info)==0&&S_ISLNK(info.st_mode));
    std::vector<dmod::Installed> mods;
    assert(dmod::discover_installed(root,mods,error)&&mods.size()==1&&mods[0].id=="other");
    assert(!dmod::uninstall_managed(root,"changed",progress,retained,error));
    std::cout<<"Managed D-Mod uninstall tests passed (clean, saves, modified/custom files, links, other quests, traversal)\n";
}
