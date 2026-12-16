// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_store.h"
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
namespace dmod {
namespace {
bool directory(const std::string &p) {
    int fd=open(p.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    return fd>=0&&close(fd)==0;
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
bool line(FILE*f,std::string&out) {
    char buffer[1024];
    if(!fgets(buffer,sizeof(buffer),f))return false;
    const auto n=strlen(buffer);
    if(!n||buffer[n-1]!='\n')return false;
    out.assign(buffer,n-1);return true;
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
    if(fd<0)return false;
    struct stat st;
    bool ok=fstat(fd,&st)==0&&S_ISREG(st.st_mode)&&st.st_nlink==1&&st.st_size>=0&&
        static_cast<std::uint64_t>(st.st_size)==want;
    return close(fd)==0&&ok;
}
}
bool managed_id(const std::string&id) {
    if(id.empty()||id.size()>64||id=="dink")return false;
    for(std::size_t i=0;i<id.size();++i) {
        char c=id[i];
        if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||(i&&(c=='-'||c=='_'))))return false;
    }
    return true;
}
bool read_installed(const std::string&root,const std::string&id,Installed&out) {
    if(!managed_id(id)||!directory(root)||!directory(root+"/dmods")||!directory(root+"/dmods/"+id))return false;
    Installed mod;
    mod.id=id;mod.path=root+"/dmods/"+id;
    const auto path=mod.path+"/freedink-dmod-v1.txt";
    int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return false;
    struct stat st;
    if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)||st.st_nlink!=1||st.st_size<1||st.st_size>12001024){close(fd);return false;}
    FILE*f=fdopen(fd,"rb");
    if(!f){close(fd);return false;}
    std::string s,engine;
    std::uint64_t count=0;
    bool ok=line(f,s)&&s=="FDD1"&&line(f,s)&&s==id&&line(f,mod.title)&&
        !mod.title.empty()&&mod.title.size()<=100&&line(f,engine)&&
        (engine=="unknown"||engine=="classic"||engine=="hd")&&line(f,s)&&
        number(s,20000,count)&&count>0&&line(f,s)&&number(s,4ULL*1024*1024*1024,mod.bytes)&&mod.bytes>0;
    for(unsigned char c:mod.title)if(c<32||c>=127||c=='`')ok=false;
    std::uint64_t total=0;
    std::set<std::string> names,core;
    for(std::uint64_t i=0;ok&&i<count;++i) {
        if(!line(f,s)||s.size()<68||s[64]!='\t'){ok=false;break;}
        for(std::size_t k=0;k<64;++k)if(!((s[k]>='0'&&s[k]<='9')||(s[k]>='a'&&s[k]<='f')))ok=false;
        auto tab=s.find('\t',65);
        std::uint64_t size=0;
        if(!ok||tab==std::string::npos||!number(s.substr(65,tab-65),512ULL*1024*1024,size)){ok=false;break;}
        auto rel=s.substr(tab+1), key=lower(rel);
        if(!valid_relative(rel)||!names.insert(key).second||size>mod.bytes-total){ok=false;break;}
        total+=size;
        if(key=="dink.dat"||key=="map.dat"||key=="dink.ini"||
           key=="story/main.c"||key=="story/main.d"||key=="story/start.c"||key=="story/start.d") {
            if(size&&file_size(mod.path,rel,size))core.insert(key);else ok=false;
        }
    }
    if(ok&&fgetc(f)!=EOF)ok=false;
    if(fclose(f)!=0)ok=false;
    if(!ok||total!=mod.bytes||!core.count("dink.dat")||!core.count("map.dat")||!core.count("dink.ini")||
       !(core.count("story/main.c")||core.count("story/main.d")||core.count("story/start.c")||core.count("story/start.d")))return false;
    mod.files=static_cast<unsigned>(count);out=std::move(mod);return true;
}
bool discover_installed(const std::string&root,std::vector<Installed>&out,std::string&error) {
    std::vector<Installed> result;
    const auto mods=root+"/dmods";
    int fd=open(mods.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd<0){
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
    for(const auto&id:ids){Installed m;if(read_installed(root,id,m))result.push_back(m);}
    std::sort(result.begin(),result.end(),[](const Installed&a,const Installed&b){
        return lower(a.title)<lower(b.title)||(lower(a.title)==lower(b.title)&&a.id<b.id);
    });
    out.swap(result);error.clear();return true;
}
}
