// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_archive.h"
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <map>
#include <set>

namespace dmod {
namespace {
constexpr std::uint64_t max_file=512ULL*1024*1024, max_total=4ULL*1024*1024*1024;
constexpr std::size_t max_entries=20000, max_path=512;
std::string lower(std::string s) {
    for(char &c:s) if(c>='A'&&c<='Z') c+='a'-'A';
    return s;
}
bool begins(const std::string&s,const std::string&p) {return s.compare(0,p.size(),p)==0;}
bool ends(const std::string&s,const std::string&p) {
    return s.size()>=p.size()&&s.compare(s.size()-p.size(),p.size(),p)==0;
}
bool reserved(std::string stem) {
    stem=lower(stem.substr(0,stem.find('.')));
    while(!stem.empty()&&stem.back()==' ') stem.pop_back();
    return stem=="con"||stem=="prn"||stem=="aux"||stem=="nul"||
           (stem.size()==4&&(begins(stem,"com")||begins(stem,"lpt"))&&
            stem[3]>='1'&&stem[3]<='9');
}
bool path_parts(const char *raw,bool directory,std::vector<std::string>&parts) {
    if(!raw||!*raw||*raw=='/') return false;
    std::string path(raw);
    if(path.size()>max_path) return false;
    while(begins(path,"./")) path.erase(0,2);
    if(directory) {
        while(!path.empty()&&path.back()=='/') path.pop_back();
        if(path.empty()||path==".") return true;
    }
    if(path.empty()||path.front()=='/') return false;
    std::size_t start=0;
    while(start<=path.size()) {
        auto end=path.find('/',start);
        const auto part=path.substr(start,end==std::string::npos?end:end-start);
        // Initial native importer accepts only ASCII paths to avoid ambiguous
        // case-folding and incompatible filenames across the PS5 and Setup.
        if(part.empty()||part=="."||part==".."||part.size()>120||
            part.back()=='.'||part.back()==' '||reserved(part)) return false;
        for(unsigned char c:part)
            if(c<32||c>=127||std::string("\\:*?\"<>|").find(c)!=std::string::npos) return false;
        parts.push_back(part);
        if(end==std::string::npos) break;
        start=end+1;
    }
    return true;
}
bool protected_path(const std::string &relative) {
    auto name=lower(relative);
    if(name=="freedink-dmod-v1.txt") return true;
    std::size_t pos=0;
    while(pos<name.size()) {
        auto end=name.find('/',pos);
        auto part=name.substr(pos,end==std::string::npos?end:end-pos);
        if(part=="save"&&name.substr(0,pos)=="graphics/inter/") {}
        else if(part=="save"||part=="saves"||part=="dmods"||part=="dmod-saves"||
                part=="debug.txt"||ends(part,".asset-pack.tmp")||
                (begins(part,"save")&&ends(part,".dat"))) return true;
        if(end==std::string::npos) break;
        pos=end+1;
    }
    return false;
}
struct Entry {
    std::string name;
    bool dir;
    std::uint64_t size;
};
struct Reader {
    archive *a=archive_read_new();
    ~Reader(){if(a) archive_read_free(a);}
};
bool core(const std::map<std::string,Entry>&entries,const std::string&prefix) {
    auto nonempty=[&](const char *name) {
        const auto it=entries.find(lower(prefix+name));
        return it!=entries.end()&&!it->second.dir&&it->second.size>0;
    };
    return nonempty("dink.dat")&&nonempty("dink.ini")&&nonempty("map.dat")&&
        (nonempty("story/main.c")||nonempty("story/main.d")||
         nonempty("story/start.c")||nonempty("story/start.d"));
}
}
bool inspect_archive(std::FILE *source,const std::atomic<bool>&cancelled,
                     ArchivePlan&out,std::string&error) {
    if(!source||cancelled.load()||std::fseek(source,0,SEEK_SET)!=0) {
        error="Archive unavailable or cancelled";return false;
    }
    Reader reader;
    auto *a=reader.a;
    if(!a||archive_read_support_filter_bzip2(a)!=ARCHIVE_OK||
       archive_read_support_format_tar(a)!=ARCHIVE_OK||
       archive_read_open_FILE(a,source)!=ARCHIVE_OK) {
        error="Cannot open D-Mod tar/bzip2 archive";return false;
    }
    std::map<std::string,Entry> entries;
    std::size_t count=0;
    std::uint64_t total=0;
    archive_entry *entry=nullptr;
    int result;
    char buffer[32768];
    while((result=archive_read_next_header(a,&entry))==ARCHIVE_OK) {
        if(cancelled.load()) {error="Archive inspection cancelled";return false;}
        if(++count>max_entries||archive_filter_code(a,0)!=ARCHIVE_FILTER_BZIP2) {
            error="Unsupported archive compression or entry count";return false;
        }
        const auto type=archive_entry_filetype(entry);
        const bool dir=type==AE_IFDIR;
        const auto size=archive_entry_size(entry);
        std::vector<std::string> parts;
        if((!dir&&type!=AE_IFREG)||archive_entry_symlink(entry)||archive_entry_hardlink(entry)||
            archive_entry_sparse_count(entry)>0||!archive_entry_size_is_set(entry)||
            size<0||static_cast<std::uint64_t>(size)>max_file||(dir&&size!=0)||
            !path_parts(archive_entry_pathname(entry),dir,parts)) {
            error="Unsafe D-Mod archive entry";return false;
        }
        if(static_cast<std::uint64_t>(size)>max_total-total) {
            error="D-Mod unpacked size limit exceeded";return false;
        }
        total+=static_cast<std::uint64_t>(size);
        std::string name;
        for(std::size_t i=0;i<parts.size();++i) {
            if(i) name+='/';
            name+=parts[i];
            const bool folder=i+1<parts.size()||dir;
            auto key=lower(name);
            const auto it=entries.find(key);
            if(it!=entries.end()) {
                if(it->second.name!=name||!folder||!it->second.dir) {
                    error="Duplicate or conflicting D-Mod archive path";return false;
                }
            } else {
                if(entries.size()>=max_entries) {error="Expanded path count exceeded";return false;}
                entries.emplace(key,Entry{name,folder,folder?0:static_cast<std::uint64_t>(size)});
            }
        }
        // Read every payload to exercise decompression and reject short reads.
        std::uint64_t read=0;
        la_ssize_t n;
        while((n=archive_read_data(a,buffer,sizeof(buffer)))>0) {
            if(cancelled.load()) {error="Archive inspection cancelled";return false;}
            read+=static_cast<std::uint64_t>(n);
            if(read>static_cast<std::uint64_t>(size)) {
                error="Archive entry size mismatch";return false;
            }
        }
        if(n<0||read!=static_cast<std::uint64_t>(size)) {
            error="Truncated or corrupted D-Mod archive";return false;
        }
    }
    if(result!=ARCHIVE_EOF||count==0||archive_read_close(a)!=ARCHIVE_OK) {
        error="Truncated or invalid D-Mod archive";return false;
    }
    std::vector<std::string> roots;
    if(core(entries,"")) roots.emplace_back("");
    for(const auto &pair:entries) {
        const auto &e=pair.second;
        if(e.dir&&e.name.find('/')==std::string::npos&&core(entries,e.name+"/"))
            roots.push_back(e.name+"/");
    }
    if(roots.size()!=1) {error="Expected exactly one complete D-Mod";return false;}
    ArchivePlan plan;
    const auto &prefix=roots.front();
    plan.wrapper=prefix.empty()?prefix:prefix.substr(0,prefix.size()-1);
    for(const auto &pair:entries) {
        const auto&e=pair.second;
        if(e.dir||!begins(e.name,prefix)) continue;
        const auto rel=e.name.substr(prefix.size());
        if(protected_path(rel)) continue;
        plan.files.push_back({rel,e.size});plan.bytes+=e.size;
    }
    out=std::move(plan);error.clear();return true;
}
}
