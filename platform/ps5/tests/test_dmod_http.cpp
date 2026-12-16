// SPDX-License-Identifier: GPL-3.0-or-later
#include "../online/dmod_http.h"
#include <cassert>
#include <iostream>
using namespace dmod;
int main(int argc,char **argv) {
    assert(argc==2 || argc==3);
    std::string error;
    TransferProgress progress;
    std::vector<CatalogEntry> entries;
    {
        HttpSession disabled("");
        assert(!disabled.catalog(entries,progress,error));
    }
    HttpSession client(argv[1]);
    progress.cancelled.store(true);
    assert(!client.catalog(entries,progress,error));
    assert(entries.empty());
    progress.cancelled.store(false);
    CatalogEntry bad;
    bad.url="https://example.org/download/a.dmod";
    std::FILE *stage=std::tmpfile();
    assert(stage);
    assert(!client.download(bad,stage,progress,error));
    assert(std::ftell(stage)==0);
    std::fclose(stage);
    if(argc==3) {
        assert(std::string(argv[2])=="--live");
        if(!client.catalog(entries,progress,error)) {std::cerr<<error<<"\n";return 1;}
        assert(!entries.empty());
        std::cout<<"HTTPS catalog: "<<entries.size()<<" entries, "<<progress.received.load()<<" bytes\n";
    }
    std::cout<<"HTTP policy tests passed\n";
}
