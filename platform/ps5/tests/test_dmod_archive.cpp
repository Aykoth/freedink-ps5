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
        const auto previous=plan.files.size();
        bool ok=dmod::inspect_archive(f,cancel,plan,error);
        const std::string path=argv[i];
        if(path.find("01-valid.zip")!=std::string::npos) {
            assert(ok&&plan.wrapper=="zipdemo"&&plan.files.size()==6);
            dmod::Installed installed,discovered;
            dmod::ArchiveProgress progress;
            assert(dmod::install_archive(f,argv[1],"archive.zip",cancel,installed,error,&progress,{},true));
            assert(installed.title=="ZIP Adventure v2.06");
            assert(progress.phase.load()==dmod::ArchivePhase::Publishing);
            assert(progress.bytes.load()==progress.total.load()&&progress.total.load()==installed.bytes);
            assert(dmod::read_installed(argv[1],"zipdemo",discovered)&&discovered.title==installed.title);
            std::fclose(f);continue;
        }
        if(path.find("04-wrapped.zip")!=std::string::npos) {
            assert(!ok);
            dmod::Installed installed,discovered;
            dmod::ArchiveProgress progress;
            assert(dmod::install_archive(f,argv[1],"wrapped.zip",cancel,installed,error,&progress,{},true));
            assert(installed.id=="wrapdemo"&&installed.title=="Wrapped Adventure v1.0");
            assert(dmod::read_installed(argv[1],"wrapdemo",discovered));
            assert(!dmod::install_archive(f,argv[1],"wrapped.zip",cancel,installed,error,&progress,{},true));
            std::fclose(f);continue;
        }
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
            assert(plan.files.size()==previous); // previous plan remains intact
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
