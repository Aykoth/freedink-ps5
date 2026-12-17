// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cstdint>
#include <atomic>
#include <string>
#include <vector>
#include <sys/stat.h>
namespace dmod {
struct Installed {
    std::string id,title,path;
    std::uint64_t bytes=0;
    unsigned files=0;
};
// Read a bounded, printable title from an explicitly named metadata file.
std::string metadata_title(const std::string &path);
bool archive_filename(const std::string &name);
// A one-use deletion ticket for the exact incoming archive that was
// successfully installed. Keeps the incoming directory descriptor open.
class IncomingArchiveTicket {
    int directory_fd_=-1;
    std::string root_,name_;
    struct stat original_={};
public:
    IncomingArchiveTicket()=default;
    ~IncomingArchiveTicket(){reset();}
    IncomingArchiveTicket(const IncomingArchiveTicket&)=delete;
    IncomingArchiveTicket& operator=(const IncomingArchiveTicket&)=delete;
    bool available()const{return directory_fd_>=0;}
    const std::string& name()const{return name_;}
    void reset();
    bool remember(const std::string&data_root,const std::string&name,int source_fd,const struct stat&before);
    bool erase(std::string&error);
};
bool managed_id(const std::string &id);
bool discover_installed(const std::string &data_root,std::vector<Installed>&out,std::string&error);
bool read_installed(const std::string &data_root,const std::string &id,Installed&out);
struct UninstallProgress {
    std::atomic<unsigned> processed{0},total{0};
};
// Atomically retire a verified managed quest, then remove its recorded game
// files only. Unrecognized/changed files remain in a private retired folder.
// The independent dmod-saves namespace is never accessed.
bool uninstall_managed(const std::string&data_root,const std::string&id,
                       UninstallProgress&progress,std::string&retained,std::string&error);
}
