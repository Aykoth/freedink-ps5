// SPDX-License-Identifier: GPL-3.0-or-later
#include "../online/dmod_archive.h"
#include <cassert>
#include <iostream>
int main(int argc,char**argv) {
    assert(argc>=3);
    std::atomic<bool> cancel{false};
    dmod::ArchivePlan plan;
    std::string error;
    for(int i=1;i<argc;++i) {
        std::FILE *f=std::fopen(argv[i],"rb");
        assert(f);
        bool ok=dmod::inspect_archive(f,cancel,plan,error);
        if(i<=2) {
            if(!ok){std::cerr<<argv[i]<<": "<<error<<"\n";return 1;}
            assert(plan.files.size()==5);
            assert(plan.wrapper==(i==1?"demo":""));
            assert(plan.bytes==5);
            cancel.store(true);
            assert(!dmod::inspect_archive(f,cancel,plan,error));
            cancel.store(false);
        } else {
            if(ok){std::cerr<<"Unexpected valid archive: "<<argv[i]<<"\n";return 1;}
            assert(plan.files.size()==5); // previous plan remains intact
        }
        std::fclose(f);
    }
    std::cout<<"Native archive preflight tests passed ("<<argc-1<<" fixtures)\n";
}
