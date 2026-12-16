// SPDX-License-Identifier: GPL-3.0-or-later
#include "../online/dmod_archive.h"
#include <cassert>
#include <iostream>
int main(int argc,char**argv) {
    assert(argc>=4);
    std::atomic<bool> cancel{false};
    dmod::ArchivePlan plan;
    std::string error;
    for(int i=2;i<argc;++i) {
        std::FILE *f=std::fopen(argv[i],"rb");
        assert(f);
        bool ok=dmod::inspect_archive(f,cancel,plan,error);
        if(i<=3) {
            if(!ok){std::cerr<<argv[i]<<": "<<error<<"\n";return 1;}
            assert(plan.files.size()==5);
            assert(plan.wrapper==(i==2?"demo":""));
            assert(plan.bytes==5);
            cancel.store(true);
            assert(!dmod::inspect_archive(f,cancel,plan,error));
            cancel.store(false);
        } else {
            if(ok){std::cerr<<"Unexpected valid archive: "<<argv[i]<<"\n";return 1;}
            assert(plan.files.size()==5); // previous plan remains intact
        }
        if(i==2) {
            dmod::Installed installed;
            assert(dmod::install_archive(f,argv[1],"Demo Adventure",cancel,installed,error));
            assert(installed.id=="demo"&&installed.files==5&&installed.bytes==5);
            dmod::Installed discovered;
            assert(dmod::read_installed(argv[1],"demo",discovered));
            assert(!dmod::install_archive(f,argv[1],"Demo Adventure",cancel,installed,error));
        } else if(i>3) {
            dmod::Installed installed;
            assert(!dmod::install_archive(f,argv[1],"Bad Archive",cancel,installed,error));
        }
        std::fclose(f);
    }
    std::cout<<"Native archive preflight tests passed ("<<argc-2<<" fixtures)\n";
}
