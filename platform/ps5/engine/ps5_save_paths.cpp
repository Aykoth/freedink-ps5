// SPDX-License-Identifier: GPL-3.0-or-later
#include "ps5_save_paths.h"
#include "ps5_regular_file.h"
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <limits.h>
#include <unistd.h>

Ps5SaveScope ps5_save_scope;

namespace {
// Keep the PS5 pathname limit even when running host tests on Linux.
const size_t path_limit=1024;
const size_t component_limit=120;

bool real_directory(const char *path,std::string &resolved) {
    char canonical[PATH_MAX];
    struct stat st;
    if (!path || !realpath(path,canonical) || stat(canonical,&st)!=0 ||
        !S_ISDIR(st.st_mode)) return false;
    resolved=canonical;
    return resolved.size()<path_limit;
}

// Match the already hardware-tested asset extractor. The PS5 runtime's
// lstat-based directory probe rejected the valid data root at startup.
bool regular_directory(const std::string &path,bool create) {
    int fd=open(path.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if (fd>=0) return close(fd)==0;
    if (!create || errno!=ENOENT) return false;
    if (mkdir(path.c_str(),0777)!=0 && errno!=EEXIST) return false;
    fd=open(path.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    return fd>=0 && close(fd)==0;
}

bool begins(const std::string &s,const std::string &prefix) {
    return s.compare(0,prefix.size(),prefix)==0;
}

bool managed_id(const std::string &id) {
    if (id.empty() || id.size()>64) return false;
    for (size_t i=0;i<id.size();++i) {
        char c=id[i];
        if (!((c>='a' && c<='z') || (c>='0' && c<='9') ||
              (i>0 && (c=='_' || c=='-')))) return false;
    }
    return true;
}

// Reversible encoding, not a hash: equal basenames and different full paths
// cannot collide. Hex chunks keep component lengths within filesystem limits.
std::string external_key(const std::string &canonical) {
    const char hex[]="0123456789abcdef";
    std::string key;
    size_t chunk=0;
    for (unsigned char c:canonical) {
        if (chunk==component_limit) {key+='/';chunk=0;}
        key+=hex[c>>4];key+=hex[c&15];chunk+=2;
    }
    return key+"/slots";
}

bool isolated_file_info(const std::string &path,struct stat &info,bool allow_missing,bool allow_unknown) {
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if (fd<0) return allow_missing && errno==ENOENT;
    const bool ok=fstat(fd,&info)==0 && ps5_regular_file(info,allow_unknown);
    return close(fd)==0 && ok;
}
}

void Ps5SaveScope::clear() {
    root_.clear();directory_.clear();base_=false;
}

bool Ps5SaveScope::configure(const char *data_root,const char *game_directory) {
    clear();
    if (!data_root || !game_directory || data_root[0]!='/') return false;
    std::string root=data_root;
    while (root.size()>1 && root.back()=='/') root.pop_back();
    if (root=="/" || root.size()+80>=path_limit) return false;

    const std::string base=root+"/dink";
    std::string game=game_directory;
    while (game.size()>1 && game.back()=='/') game.pop_back();
    if (game==base) {
        // paths_init already validated the campaign directory. Preserve
        // the exact legacy scope without new filesystem probes at startup.
        root_=root;directory_=base+"/saves";base_=true;
        return true;
    }

    // For the exact managed tree every component is opened NOFOLLOW.
    // This also avoids relying on the PS5 libc realpath/lstat path for a
    // layout whose identity is already fixed by its validated stable ID.
    const std::string managed_prefix=root+"/dmods/";
    if (begins(game,managed_prefix)) {
        const std::string id=game.substr(managed_prefix.size());
        if (managed_id(id)) {
            const std::string dir=root+"/dmod-saves/installed/"+id;
            if (!regular_directory(root,false) || !regular_directory(root+"/dmods",false) ||
                !regular_directory(game,false) || dir.size()+80>=path_limit) return false;
            root_=root;directory_=dir;return true;
        }
    }
    std::string canonical_root,canonical_game,canonical_base;
    if (!regular_directory(root,false) ||
        !real_directory(root.c_str(),canonical_root) ||
        !real_directory(game.c_str(),canonical_game) ||
        !real_directory(base.c_str(),canonical_base)) return false;
    // A D-Mod path alias, or a directory inside the campaign or its save
    // tree, must never grant access to campaign saves.
    if (canonical_game==canonical_base ||
        begins(canonical_game,canonical_base+"/") ||
        canonical_game==canonical_root ||
        canonical_game==canonical_root+"/dmod-saves" ||
        begins(canonical_game,canonical_root+"/dmod-saves/")) return false;

    const std::string prefix=canonical_root+"/dmods/";
    std::string dir=root+"/dmod-saves/";
    const std::string id=begins(canonical_game,prefix)?
        canonical_game.substr(prefix.size()):std::string();
    if (managed_id(id)) dir+="installed/"+id;
    else dir+="external/"+external_key(canonical_game);

    // Reserve room for save slot names and unique temporary suffixes.
    if (dir.size()+80>=path_limit) return false;
    root_=root;directory_=dir;
    return true;
}

bool Ps5SaveScope::slot_path(int slot,bool create,std::string &path) const {
    path.clear();
    // Slot zero is retained for scripts that use it; negative sentinels
    // cannot refer to a save. Higher positive script slots remain valid.
    if (!ready() || slot<0) return false;
    if (base_) {
        // Preserve legacy base-campaign behavior: read operations use the
        // existing path directly, writes can create the saves directory.
        if (create) {
            struct stat st;
            if (stat(directory_.c_str(),&st)!=0) {
                if (mkdir(directory_.c_str(),0777)!=0 && errno!=EEXIST) return false;
            } else if (!S_ISDIR(st.st_mode)) return false;
        }
    } else {
        if (!regular_directory(root_,false)) return false;
        size_t end=root_.size();
        while (end<directory_.size()) {
            end=directory_.find('/',end+1);
            if (end==std::string::npos) end=directory_.size();
            if (!regular_directory(directory_.substr(0,end),create)) return false;
        }
    }
    char name[48];
    int n=snprintf(name,sizeof(name),"/save%d.dat",slot);
    if (n<0 || size_t(n)>=sizeof(name)) return false;
    path=directory_+name;
    if (path.size()>=path_limit) return false;
    if (base_) return true;
    struct stat info;
    return isolated_file_info(path,info,create,begins(directory_,root_+"/dmod-saves/installed/"));
}

FILE *Ps5SaveScope::fopen_slot(int slot,const char *mode) const {
    // Only the modes used by FreeDink's save/metadata readers and writers.
    if (!mode) return nullptr;
    const bool read=!strcmp(mode,"rb"), update=!strcmp(mode,"rb+");
    const bool write=!strcmp(mode,"wb"), append=!strcmp(mode,"ab");
    if (!read && !update && !write && !append) return nullptr;
#ifdef FREEDINK_PS5
    // Managed writes (including play-time metadata) use write_slot's
    // exclusive temp file + atomic rename, never an in-place FILE* update.
    if (!base_ && !read) return nullptr;
#endif
    std::string path;
    if (!slot_path(slot,write || append,path)) return nullptr;
    // Preserve the console's established stdio metadata path.
    return fopen(path.c_str(),mode);
}

bool Ps5SaveScope::stat_slot(int slot,struct stat &info) const {
    std::string path;
    if (!slot_path(slot,false,path)) return false;
    return base_ ? (stat(path.c_str(),&info)==0 && S_ISREG(info.st_mode)) :
        isolated_file_info(path,info,false,begins(directory_,root_+"/dmod-saves/installed/"));
}

bool Ps5SaveScope::read_slot(int slot,void *buffer,size_t capacity,size_t &length) const {
    length=0;
    std::string path;
    if (!buffer || !capacity || !slot_path(slot,false,path)) return false;
    int fd=open(path.c_str(),base_?O_RDONLY:(O_RDONLY|O_NOFOLLOW|O_NONBLOCK));
    if (fd<0) return false;
    struct stat st;
    bool ok=base_ || (fstat(fd,&st)==0 && ps5_regular_file(st,begins(directory_,root_+"/dmod-saves/installed/")));
    auto *data=static_cast<unsigned char *>(buffer);
    while (ok && length<capacity) {
        ssize_t n=read(fd,data+length,capacity-length);
        if (n<0 && errno==EINTR) continue;
        if (n<0) {ok=false;break;}
        if (!n) break;
        length+=size_t(n);
    }
    return close(fd)==0 && ok;
}

bool Ps5SaveScope::write_slot(int slot,const void *buffer,size_t length) const {
    std::string path;
    if (!buffer || !length || !slot_path(slot,true,path)) return false;
    // Exclusive temporary file in the same namespace; old saves are only
    // replaced after the entire write and close succeed. Never truncate a
    // pre-existing temporary file or a symlink.
    int fd=-1;
    std::string temp;
    static unsigned serial=0;
    if (base_) {
        // This write/rename sequence was validated on the console before
        // D-Mod isolation. Do not make an untested syscall a base save
        // prerequisite.
        temp=path+".tmp";
        fd=open(temp.c_str(),O_WRONLY|O_CREAT|O_TRUNC,0666);
    } else {
        for (int i=0;i<8;++i) {
            char suffix[48];
            snprintf(suffix,sizeof(suffix),".tmp.%u",++serial);
            temp=path+suffix;
            fd=open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0666);
            if (fd>=0 || errno!=EEXIST) break;
        }
    }
    if (fd<0) return false;
    size_t off=0;
    const auto *data=static_cast<const unsigned char *>(buffer);
    while (off<length) {
        ssize_t n=write(fd,data+off,length-off);
        if (n<0 && errno==EINTR) continue;
        if (n<=0) break;
        off+=size_t(n);
    }
    bool ok=close(fd)==0 && off==length;
    if (ok && rename(temp.c_str(),path.c_str())==0) return true;
    unlink(temp.c_str());
    return false;
}
