// SPDX-License-Identifier: GPL-3.0-or-later
#include "../online/dmod_store.h"
#include <cassert>
#include <cstdio>
#include <iostream>
#include <unistd.h>
int main(int argc,char**argv) {
    assert(argc==2);
    std::vector<dmod::Installed> mods;
    std::string error;
    assert(dmod::discover_installed(argv[1],mods,error));
    assert(mods.size()==1&&mods[0].id=="island"&&mods[0].title=="Example D-Mod");
    const auto root=std::string(argv[1]);
    const auto path=mods[0].path;
    // A partial mod and an alias must not become managed installations.
    dmod::Installed value;
    assert(!dmod::read_installed(root,"partial",value));
    assert(!dmod::read_installed(root,"alias",value));
    assert(!dmod::read_installed(root,"../dink",value));
    assert(unlink((path+"/map.dat").c_str())==0);
    assert(!dmod::read_installed(root,"island",value));
    assert(dmod::discover_installed(root,mods,error)&&mods.empty());
    std::cout<<"Managed D-Mod discovery tests passed\n";
}
