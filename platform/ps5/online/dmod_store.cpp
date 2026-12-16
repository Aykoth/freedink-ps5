// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_store.h"
#include "../engine/ps5_regular_file.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstddef>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <set>
#include <sys/stat.h>
#include <unistd.h>
#ifdef FREEDINK_PS5
extern "C" void fd_checkpoint(const char *);
#endif
namespace dmod {
namespace {
void trace(const char *op,const std::string &name,int code=0) {
#ifdef FREEDINK_PS5
    char msg[768];
    snprintf(msg,sizeof(msg),"dmod: %s %s (code=%d)\n",op,name.c_str(),code);
    fd_checkpoint(msg);
#else
    (void)op;(void)name;(void)code;
#endif
}

bool directory(const std::string &p) {
    int fd=open(p.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0){trace("directory open failed",p,errno);return false;}
    return close(fd)==0;
}
bool number(const std::string&s,std::uint64_t max,std::uint64_t&out) {
    if(s.empty()||s.size()>20) return false;
    std::uint64_t n=0;
    for(char c:s) {
        if(c<'0'||c>'9'||n>max/10||(n==max/10&&static_cast<unsigned>(c-'0')>max%10))return false;
        n=n*10+static_cast<unsigned>(c-'0');
    }
    out=n;return true;
}
// Use native descriptor read, as in the asset extractor and save reader.
// Avoid passing a kernel descriptor into the custom PS5 stdio runtime.
bool line(const std::string&data,std::size_t&pos,std::string&out) {
    if(pos>=data.size())return false;
    auto end=data.find('\n',pos);
    if(end==std::string::npos||end-pos>1023)return false;
    out=data.substr(pos,end-pos);pos=end+1;return true;
}
std::string lower(std::string s) {
    for(char&c:s) if(c>='A'&&c<='Z')c+='a'-'A';
    return s;
}
bool valid_relative(const std::string&path) {
    if(path.empty()||path.size()>512||path.front()=='/'||path.back()=='/')return false;
    std::size_t pos=0;
    while(pos<path.size()) {
        auto end=path.find('/',pos);
        const auto p=path.substr(pos,end==std::string::npos?end:end-pos);
        if(p.empty()||p=="."||p==".."||p.size()>255||p.back()=='.'||p.back()==' ')return false;
        for(unsigned char c:p) if(c<32||c==127||std::string("\\:*?\"<>|").find(c)!=std::string::npos)return false;
        if(end==std::string::npos)break;
        pos=end+1;
    }
    return true;
}
bool file_size(const std::string&root,const std::string&relative,std::uint64_t want) {
    if(!valid_relative(relative))return false;
    for(auto pos=relative.find('/');pos!=std::string::npos;pos=relative.find('/',pos+1))
        if(!directory(root+"/"+relative.substr(0,pos)))return false;
    const auto p=root+"/"+relative;
    const int fd=open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0){trace("core open failed",p,errno);return false;}
    struct stat st={};
    int rc=fstat(fd,&st);
    bool ok=rc==0&&ps5_regular_file(st,true)&&st.st_size>=0&&
        static_cast<std::uint64_t>(st.st_size)==want;
    if(!ok) {
        char msg[192];
        snprintf(msg,sizeof(msg),"core fstat rc=%d mode=%o nlink=%llu size=%lld want=%llu",
            rc,unsigned(st.st_mode),(unsigned long long)st.st_nlink,
            (long long)st.st_size,(unsigned long long)want);
        trace(msg,p,errno);
    }
    return close(fd)==0&&ok;
}
}
bool archive_filename(const std::string&name) {
    const auto s=lower(name);
    for(const std::string suffix:{".dmod",".tar.bz2",".zip"})
        if(s.size()>suffix.size()&&s.compare(s.size()-suffix.size(),suffix.size(),suffix)==0)return true;
    return false;
}
namespace {
bool safe_incoming_name(const std::string&name) {
    if(name.empty()||name.size()>255||name.front()=='.'||!archive_filename(name))return false;
    for(unsigned char c:name)if(c<32||c==127||c=='/'||c=='\\')return false;
    return true;
}
bool same_source(const struct stat&a,const struct stat&b) {
    return ps5_regular_file(a,true)&&ps5_regular_file(b,true)&&a.st_size>0&&
        a.st_dev==b.st_dev&&a.st_ino==b.st_ino&&a.st_size==b.st_size&&
        a.st_mtim.tv_sec==b.st_mtim.tv_sec&&a.st_mtim.tv_nsec==b.st_mtim.tv_nsec&&
        a.st_ctim.tv_sec==b.st_ctim.tv_sec&&a.st_ctim.tv_nsec==b.st_ctim.tv_nsec;
}
bool verify_source(const std::string&path,const struct stat&original) {
    trace("archive ticket checking path",path);
    int f=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(f<0)return false;
    struct stat now={};
    const bool match=fstat(f,&now)==0&&same_source(original,now);
    return close(f)==0&&match;
}
bool same_directory(int held,const std::string&path) {
    struct stat previous={},current={};
    if(held<0||fstat(held,&previous)!=0||!S_ISDIR(previous.st_mode))return false;
    int fd=open(path.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0)return false;
    const bool match=fstat(fd,&current)==0&&S_ISDIR(current.st_mode)&&
        previous.st_dev==current.st_dev&&previous.st_ino==current.st_ino&&
        (previous.st_ino!=0||
            (previous.st_ctim.tv_sec==current.st_ctim.tv_sec&&previous.st_ctim.tv_nsec==current.st_ctim.tv_nsec));
    return close(fd)==0&&match;
}
}
void IncomingArchiveTicket::reset() {
    if(directory_fd_>=0)close(directory_fd_);
    directory_fd_=-1;root_.clear();name_.clear();original_={};
}
bool IncomingArchiveTicket::remember(const std::string&root,const std::string&name,int source_fd,const struct stat&before) {
    reset();
    trace("archive ticket capture",name);
    struct stat after={};
    if(!safe_incoming_name(name)||source_fd<0||fstat(source_fd,&after)!=0||!same_source(before,after)||
       !directory(root)){trace("archive ticket source rejected",name);return false;}
    const std::string incoming=root+"/incoming";
    int fd=open(incoming.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0){trace("archive ticket directory rejected",incoming,errno);return false;}
    if(!verify_source(incoming+"/"+name,before)||!same_directory(fd,incoming)){
        close(fd);trace("archive ticket identity rejected",name);return false;
    }
    directory_fd_=fd;root_=root;name_=name;original_=before;
    trace("archive ticket ready",name);return true;
}
bool IncomingArchiveTicket::erase(std::string&error) {
    const std::string incoming=root_+"/incoming",path=incoming+"/"+name_;
    if(!available()||!safe_incoming_name(name_)||!directory(root_)||
       !same_directory(directory_fd_,incoming)||!verify_source(path,original_)||
       !same_directory(directory_fd_,incoming)) {
        error="Installation file changed or unavailable";
        reset();return false;
    }
    // The PS5 runtime has validated open/unlink but not the *at syscalls.
    // Remove only the validated archive pathname, never the installed quest.
    trace("archive ticket deleting",path);
    if(unlink(path.c_str())!=0) {
        trace("archive ticket unlink failed",path,errno);
        error="Unable to delete installation file";return false;
    }
    trace("archive ticket deleted",path);
    reset();error.clear();return true;
}
std::string metadata_title(const std::string&path) {
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return {};
    struct stat st={};
    if(fstat(fd,&st)!=0||!ps5_regular_file(st,true)||st.st_size<=0){close(fd);return {};}
    char buffer[4096];ssize_t n=read(fd,buffer,sizeof(buffer));close(fd);
    if(n<=0)return {};
    std::string raw(buffer,static_cast<std::size_t>(n)),line;
    for(unsigned char c:raw) {
        if(c=='\n'||c=='\r') {
            if(!line.empty())break;
        } else if(c>=32&&c<127&&c!='`') {
            if(c!=' '||(!line.empty()&&line.back()!=' '))line+=static_cast<char>(c);
        }
        if(line.size()==100)break;
    }
    while(!line.empty()&&line.back()==' ')line.pop_back();
    return line;
}
bool managed_id(const std::string&id) {
    if(id.empty()||id.size()>64||id=="dink")return false;
    for(std::size_t i=0;i<id.size();++i) {
        char c=id[i];
        if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||(i&&(c=='-'||c=='_'))))return false;
    }
    return true;
}
namespace {
struct ManagedFile {std::string path;std::uint64_t bytes;};
bool read_installed_impl(const std::string&root,const std::string&id,Installed&out,std::vector<ManagedFile>*files) {
    if(!managed_id(id)||!directory(root)||!directory(root+"/dmods")||!directory(root+"/dmods/"+id))return false;
    Installed mod;
    mod.id=id;mod.path=root+"/dmods/"+id;
    const auto path=mod.path+"/freedink-dmod-v1.txt";
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0){trace("manifest open failed",path,errno);return false;}
    struct stat st={};
    int rc=fstat(fd,&st);
    if(rc!=0||!ps5_regular_file(st,true)||st.st_size<1||st.st_size>12001024){
        char msg[192];
        snprintf(msg,sizeof(msg),"manifest fstat rc=%d mode=%o nlink=%llu size=%lld",
            rc,unsigned(st.st_mode),(unsigned long long)st.st_nlink,(long long)st.st_size);
        trace(msg,path,errno);close(fd);return false;
    }
    trace("manifest read-only metadata accepted",id,static_cast<int>(st.st_nlink));
    std::string data;
    char buffer[4096];bool read_ok=true;
    for(;;) {
        ssize_t n=read(fd,buffer,sizeof(buffer));
        if(n<0&&errno==EINTR)continue;
        if(n<0||data.size()+static_cast<std::size_t>(n)>static_cast<std::size_t>(st.st_size)){read_ok=false;break;}
        if(n==0)break;
        data.append(buffer,static_cast<std::size_t>(n));
    }
    if(close(fd)!=0||!read_ok||data.size()!=static_cast<std::size_t>(st.st_size)||data.find('\0')!=std::string::npos){
        trace("manifest native read failed",path,errno);return false;
    }
    std::string s,engine;
    std::size_t pos=0;
    std::uint64_t count=0;
    bool ok=line(data,pos,s)&&s=="FDD1"&&line(data,pos,s)&&s==id&&line(data,pos,mod.title)&&
        !mod.title.empty()&&mod.title.size()<=100&&line(data,pos,engine)&&
        (engine=="unknown"||engine=="classic"||engine=="hd")&&line(data,pos,s)&&
        number(s,20000,count)&&count>0&&line(data,pos,s)&&number(s,4ULL*1024*1024*1024,mod.bytes)&&mod.bytes>0;
    if(!ok)trace("manifest header invalid",id);
    for(unsigned char c:mod.title)if(c<32||c>=127||c=='`')ok=false;
    std::uint64_t total=0;
    std::string diz;
    std::set<std::string> names,core;
    for(std::uint64_t i=0;ok&&i<count;++i) {
        if(!line(data,pos,s)||s.size()<68||s[64]!='\t'){ok=false;break;}
        for(std::size_t k=0;k<64;++k)if(!((s[k]>='0'&&s[k]<='9')||(s[k]>='a'&&s[k]<='f')))ok=false;
        auto tab=s.find('\t',65);
        std::uint64_t size=0;
        if(!ok||tab==std::string::npos||!number(s.substr(65,tab-65),512ULL*1024*1024,size)){ok=false;break;}
        auto rel=s.substr(tab+1), key=lower(rel);
        if(!valid_relative(rel)||!names.insert(key).second||size>mod.bytes-total){ok=false;break;}
        total+=size;
        if(files)files->push_back({rel,size});
        if(key=="dmod.diz")diz=rel;
        if(key=="dink.dat"||key=="map.dat"||key=="dink.ini"||
           key=="story/main.c"||key=="story/main.d"||key=="story/start.c"||key=="story/start.d") {
            if(size&&file_size(mod.path,rel,size))core.insert(key);else ok=false;
        }
    }
    if(ok&&pos!=data.size())ok=false;
    if(!ok||total!=mod.bytes||!core.count("dink.dat")||!core.count("map.dat")||!core.count("dink.ini")||
       !(core.count("story/main.c")||core.count("story/main.d")||core.count("story/start.c")||core.count("story/start.d"))) {
        trace("manifest validation failed",id,static_cast<int>(core.size()));return false;
    }
    trace("managed installation accepted",id,static_cast<int>(count));
    // Legacy native imports stored an archive filename as their title.
    // Resolve metadata at read time without changing their manifest or saves.
    if(!diz.empty()&&(archive_filename(mod.title)||mod.title==mod.id)) {
        const auto name=metadata_title(mod.path+"/"+diz);
        if(!name.empty())mod.title=name;
    }
    mod.files=static_cast<unsigned>(count);out=std::move(mod);return true;
}
bool protected_removal(const std::string&path) {
    const auto name=lower(path);
    std::size_t pos=0;
    while(pos<name.size()) {
        auto end=name.find('/',pos);
        const auto part=name.substr(pos,end==std::string::npos?end:end-pos);
        const bool save_asset=part=="save"&&name.substr(0,pos)=="graphics/inter/";
        if(!save_asset&&(part=="save"||part=="saves"||part=="dmod-saves"||part=="dmods"||
            part=="debug.txt"||part=="freedink-dmod-v1.txt"||
            (part.size()>=8&&part.compare(0,4,"save")==0&&part.compare(part.size()-4,4,".dat")==0)))return true;
        if(end==std::string::npos)break;
        pos=end+1;
    }
    return false;
}
bool safe_parents(const std::string&root,const std::string&relative) {
    if(!valid_relative(relative))return false;
    for(auto p=relative.find('/');p!=std::string::npos;p=relative.find('/',p+1))
        if(!directory(root+"/"+relative.substr(0,p)))return false;
    return true;
}
}
bool read_installed(const std::string&root,const std::string&id,Installed&out) {
    return read_installed_impl(root,id,out,nullptr);
}
bool uninstall_managed(const std::string&root,const std::string&id,
                       UninstallProgress&progress,std::string&retained,std::string&error) {
    progress.processed=0;progress.total=0;retained.clear();error.clear();
    Installed mod;std::vector<ManagedFile> files;
    if(!read_installed_impl(root,id,mod,&files)) {
        error="Installed quest could not be verified";return false;
    }
    // Atomically remove the selected ID from discovery before deleting any
    // content. A private exclusive directory avoids replacement collisions.
    const auto mods=root+"/dmods";
    std::string retired;
    static unsigned serial=0;
    for(unsigned attempt=0;attempt<64;++attempt) {
        const auto candidate=mods+"/.uninstall-"+id+"-"+std::to_string(getpid())+"-"+std::to_string(++serial);
        if(mkdir(candidate.c_str(),0700)==0){retired=candidate;break;}
        if(errno!=EEXIST)break;
    }
    if(retired.empty()){error="Cannot create private uninstall directory";return false;}
    const auto quest=retired+"/quest";
    if(rename(mod.path.c_str(),quest.c_str())!=0) {
        rmdir(retired.c_str());error="Cannot retire installed quest";return false;
    }
    trace("quest retired",id);
    // Keep anything not described in the trusted managed manifest, including
    // extra files written by a script or files changed since installation.
    // Use only PS5-tested native open/fstat/unlink/rmdir/rename operations.
    if(!directory(quest)){retained=retired;return true;}
    progress.total=static_cast<unsigned>(files.size());
    std::set<std::string> folders;
    for(const auto&file:files) {
        if(!protected_removal(file.path)) {
            for(auto p=file.path.find('/');p!=std::string::npos;p=file.path.find('/',p+1))
                folders.insert(file.path.substr(0,p));
            if(file_size(quest,file.path,file.bytes)) {
                if(unlink((quest+"/"+file.path).c_str())!=0)trace("uninstall file retained",file.path,errno);
            }
        }
        progress.processed.fetch_add(1);
    }
    // Reverse lexical order removes children before parents; rmdir never
    // traverses links or removes nonempty directories.
    for(auto it=folders.rbegin();it!=folders.rend();++it) {
        if(safe_parents(quest,*it))rmdir((quest+"/"+*it).c_str());
    }
    const auto marker=quest+"/freedink-dmod-v1.txt";
    const int fd=open(marker.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd>=0) {
        struct stat st={};const bool valid=fstat(fd,&st)==0&&ps5_regular_file(st,true);
        if(close(fd)==0&&valid)unlink(marker.c_str());
    }
    if(rmdir(quest.c_str())!=0||rmdir(retired.c_str())!=0) {
        retained=retired;trace("uninstall residual files retained",retired,errno);
    }
    trace("uninstall completed",id);
    return true;
}
bool discover_installed(const std::string&root,std::vector<Installed>&out,std::string&error) {
    std::vector<Installed> result;
    const auto mods=root+"/dmods";
    int fd=open(mods.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0){
        trace("catalog directory open failed",mods,errno);
        if(errno==ENOENT){out.clear();error.clear();return true;}
        error="Cannot open D-Mods directory";return false;
    }
    std::set<std::string> ids;
#ifdef FREEDINK_PS5
    // Same native directory ABI as the hardware-tested ciconvert helper.
    alignas(16384) static char buffer[65536];
    long base=0;
    bool valid=true;
    for(;;) {
        int n=getdirentries(fd,buffer,sizeof(buffer),&base);
        trace("getdirentries",mods,n<0?-errno:n);
        if(n==0)break;
        if(n<0||n>static_cast<int>(sizeof(buffer))){valid=false;break;}
        std::size_t pos=0;
        while(pos<static_cast<std::size_t>(n)) {
            if(static_cast<std::size_t>(n)-pos<offsetof(struct dirent,d_name)+1){valid=false;break;}
            const auto *e=reinterpret_cast<const struct dirent*>(buffer+pos);
            const auto rec=e->d_reclen;
            if(rec<offsetof(struct dirent,d_name)+1||rec>static_cast<std::size_t>(n)-pos){valid=false;break;}
            if(memchr(e->d_name,0,rec-offsetof(struct dirent,d_name))&&managed_id(e->d_name))ids.insert(e->d_name);
            pos+=rec;
        }
        if(!valid||ids.size()>4096)break;
    }
    close(fd);
    if(!valid||ids.size()>4096){error="Invalid D-Mod directory listing";return false;}
#else
    DIR *dir=fdopendir(fd);
    if(!dir){close(fd);error="Cannot read D-Mods directory";return false;}
    for(;;) {
        errno=0;auto *e=readdir(dir);
        if(!e){if(errno){closedir(dir);error="Cannot read D-Mods directory";return false;}break;}
        if(managed_id(e->d_name))ids.insert(e->d_name);
        if(ids.size()>4096){closedir(dir);error="Too many D-Mods";return false;}
    }
    closedir(dir);
#endif
    trace("candidate count",mods,static_cast<int>(ids.size()));
    for(const auto&id:ids){trace("candidate",id);Installed m;if(read_installed(root,id,m))result.push_back(m);}
    trace("accepted count",mods,static_cast<int>(result.size()));
    std::sort(result.begin(),result.end(),[](const Installed&a,const Installed&b){
        return lower(a.title)<lower(b.title)||(lower(a.title)==lower(b.title)&&a.id<b.id);
    });
    out.swap(result);error.clear();return true;
}
}
