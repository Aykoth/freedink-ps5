// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace dmod {
struct Installed {
    std::string id,title,path;
    std::uint64_t bytes=0;
    unsigned files=0;
};
bool managed_id(const std::string &id);
bool discover_installed(const std::string &data_root,std::vector<Installed>&out,std::string&error);
bool read_installed(const std::string &data_root,const std::string &id,Installed&out);
}
