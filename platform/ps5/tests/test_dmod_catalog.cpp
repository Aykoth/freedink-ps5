// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_catalog.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
using namespace dmod;
int main(int argc,char **argv) {
    const std::string header="Title|URL|Author|Size|Rating|Description|Version|Last Updated|Thumbnail\n";
    const std::string a="Z Adventure|http://dinknetwork.com/download/dmods/z.dmod|Alice|1.234567|8.1|Story|v1|2022-01-02|\n";
    const std::string b="A Quest|https://www.dinknetwork.com/download/a.dmod|Bob|0||Quest|2|2024-02-01|\r\n";
    std::vector<CatalogEntry> entries;
    std::string error,url;
    assert(parse_catalog(header+a+b,entries,error));
    assert(entries.size()==2 && entries[0].bytes==1234567 && entries[0].rating_tenths==81);
    assert(entries[0].url=="https://dinknetwork.com/download/dmods/z.dmod");
    assert(filter_catalog(entries,"alice",Sort::Title)==std::vector<std::size_t>{0});
    for(auto sort:{Sort::Title,Sort::Newest})
        assert(filter_catalog(entries,"",sort).front()==1);
    assert(entries[0].rated && !entries[1].rated);
    assert(filter_catalog(entries,"",Sort::Rating).front()==0);
    for(const auto &bad:{"http://dinknetwork.com.evil.test/download/a.dmod",
                         "https://dinknetwork.com/download/../a.dmod",
                         "https://dinknetwork.com/download/%2e%2e/a.dmod",
                         "https://dinknetwork.com/download/a.dmod?x=1",
                         "file:///download/a.dmod","https://dinknetwork.com@evil.test/download/a.dmod",
                         "https://dinknetwork.com/download//a.dmod"}) assert(!download_url(bad,url));
    for(const auto &bad:{header,header+a+a,std::string("<html>error</html>"),
                        header+"Bad|https://dinknetwork.com/download/b.dmod|X|nan|5|x|1|2023-01-01|\n",
                        header+"Bad|https://dinknetwork.com/download/b.dmod|X|99999|5|x|1|2023-01-01|\n",
                        std::string(max_catalog_bytes+1,'x')}) {
        assert(!parse_catalog(bad,entries,error));assert(entries.size()==2);
    }
    if(argc==2) {
        std::ifstream stream(argv[1],std::ios::binary);
        std::string real((std::istreambuf_iterator<char>(stream)),{});
        if(!parse_catalog(real,entries,error)) {std::cerr<<error<<"\n";return 1;}
        std::cout<<"Live response fixture: "<<entries.size()<<" entries validated\n";
    }
    std::cout<<"Native catalog tests passed\n";
}
