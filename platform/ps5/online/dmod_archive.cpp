// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_archive.h"
#include <archive.h>
#include <archive_entry.h>
#include <algorithm>
#include <map>
#include <set>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/evp.h>

#ifdef FREEDINK_PS5
extern "C" void fd_checkpoint(const char *);
#endif
static void archive_trace(const char *s) {
#ifdef FREEDINK_PS5
    fd_checkpoint(s);
#else
    (void)s;
#endif
}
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
        // Some old packages carry an empty folder entry named just "\\", meaning the folder itself.
        while(ends(path,"/\\")) {
            path.erase(path.size()-2);
            while(!path.empty()&&path.back()=='/') path.pop_back();
        }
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
    archive *a=nullptr;
    Reader(){archive_trace("archive before read_new\n");a=archive_read_new();archive_trace("archive after read_new\n");}
    ~Reader(){if(a) archive_read_free(a);}
};
// Reads a bzip2 stream as a tar. About one in six catalog packages (made by old tools) stop right
// after the last file's data, without the zeros that fill its 512-byte block, and libarchive refuses
// them. Once the bzip2 stream has ended and verified, the missing zeros of that block are supplied
// here; complete() then tells whether they replaced only filler and no file data.
struct TarReader {
    Reader packed,tar;
    std::uint64_t total=0;
    bool ended=false;
    std::vector<char> block=std::vector<char>(32768); // not on the worker thread's stack
    static la_ssize_t more(archive *a,void *self,const void **out) {
        auto &r=*static_cast<TarReader*>(self);
        *out=r.block.data();
        if(r.ended) return 0;
        const la_ssize_t n=archive_read_data(r.packed.a,r.block.data(),r.block.size());
        if(n<0) {archive_set_error(a,EIO,"damaged bzip2 stream");return -1;}
        if(n>0) {r.total+=static_cast<std::uint64_t>(n);return n;}
        r.ended=true;
        const std::size_t fill=static_cast<std::size_t>((512-r.total%512)%512);
        std::fill_n(r.block.begin(),fill,'\0');
        return static_cast<la_ssize_t>(fill);
    }
    bool open(std::FILE *source) {
        archive_entry *entry=nullptr;
        return packed.a&&tar.a&&std::fseek(source,0,SEEK_SET)==0&&
            archive_read_support_filter_bzip2(packed.a)==ARCHIVE_OK&&
            archive_read_support_format_raw(packed.a)==ARCHIVE_OK&&
            archive_read_open_fd(packed.a,fileno(source),32768)==ARCHIVE_OK&&
            archive_read_next_header(packed.a,&entry)==ARCHIVE_OK&&
            archive_filter_code(packed.a,0)==ARCHIVE_FILTER_BZIP2&&
            archive_read_support_format_tar(tar.a)==ARCHIVE_OK&&
            archive_read_open(tar.a,this,nullptr,more,nullptr)==ARCHIVE_OK;
    }
    // last_size: size of the last file. Its final block is the one that was filled up.
    bool complete(std::uint64_t last_size) const {
        return total%512==0||(last_size%512!=0&&total%512>=last_size%512);
    }
};
bool supported_format(archive *a) {
    return (archive_format(a)&ARCHIVE_FORMAT_BASE_MASK)==ARCHIVE_FORMAT_TAR&&
        archive_filter_code(a,0)==ARCHIVE_FILTER_NONE;
}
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
                     ArchivePlan&out,std::string&error,ArchiveProgress *progress) {
    if(progress){progress->bytes=0;progress->total=0;progress->phase=ArchivePhase::Verifying;}
    archive_trace("archive preflight enter\n");
    if(!source||cancelled.load()||std::fseek(source,0,SEEK_SET)!=0) {
        error="Archive unavailable or cancelled";return false;
    }
    TarReader reader;
    auto *a=reader.tar.a;
    archive_trace("archive before open\n");
    const bool ready=reader.open(source);
    archive_trace("archive after open\n");
    if(!ready) {
        error="Cannot open D-Mod tar/bzip2 archive";return false;
    }
    std::map<std::string,Entry> entries;
    std::size_t count=0;
    std::uint64_t total=0,last_size=0;
    archive_entry *entry=nullptr;
    int result;
    char buffer[32768];
    archive_trace("archive before first header\n");
    while((result=archive_read_next_header(a,&entry))==ARCHIVE_OK) {
        if(count==0)archive_trace("archive first header ready\n");
        if(cancelled.load()) {error="Archive inspection cancelled";return false;}
        if(++count>max_entries||!supported_format(a)) {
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
        last_size=static_cast<std::uint64_t>(size);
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
            if(progress)progress->bytes.fetch_add(static_cast<std::uint64_t>(n));
            if(read>static_cast<std::uint64_t>(size)) {
                error="Archive entry size mismatch";return false;
            }
        }
        if(n<0||read!=static_cast<std::uint64_t>(size)) {
            error="Truncated or corrupted D-Mod archive";return false;
        }
    }
    if(result!=ARCHIVE_EOF||count==0||!reader.complete(last_size)||archive_read_close(a)!=ARCHIVE_OK) {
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

namespace {
bool dir_ok(const std::string&p,bool create) {
    int fd=open(p.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    if(fd>=0)return close(fd)==0;
    if(!create||errno!=ENOENT)return false;
    if(mkdir(p.c_str(),0777)!=0&&errno!=EEXIST)return false;
    fd=open(p.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW);
    return fd>=0&&close(fd)==0;
}
bool missing(const std::string&p) {
    int fd=open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
    if(fd>=0){close(fd);return false;}
    return errno==ENOENT;
}
std::string slug(const std::string&input) {
    std::string result;
    for(char c:lower(input)) {
        if((c>='a'&&c<='z')||(c>='0'&&c<='9'))result+=c;
        else if(!result.empty()&&result.back()!='-')result+='-';
        if(result.size()==64)break;
    }
    while(!result.empty()&&result.back()=='-')result.pop_back();
    return result;
}
std::string display_title(const std::string&input,const std::string&fallback) {
    std::string out;
    for(unsigned char c:input) {
        if(c>=32&&c<127&&c!='`')out+=static_cast<char>(c);
        if(out.size()==100)break;
    }
    return out.find_first_not_of(' ')==std::string::npos?fallback:out;
}
struct Stage {
    std::string lock,root;
    std::vector<std::string> files,dirs;
    bool published=false;
    ~Stage() {
        if(!published) {
            for(auto it=files.rbegin();it!=files.rend();++it)unlink(it->c_str());
            for(auto it=dirs.rbegin();it!=dirs.rend();++it)rmdir(it->c_str());
            if(!root.empty())rmdir(root.c_str());
        }
        if(!lock.empty())rmdir(lock.c_str());
    }
    bool parents(const std::string&relative) {
        for(auto pos=relative.find('/');pos!=std::string::npos;pos=relative.find('/',pos+1)) {
            const auto path=root+"/"+relative.substr(0,pos);
            if(mkdir(path.c_str(),0700)==0)dirs.push_back(path);
            else if(errno!=EEXIST||!dir_ok(path,false))return false;
        }
        return true;
    }
};
struct Digest {
    EVP_MD_CTX *ctx=EVP_MD_CTX_new();
    ~Digest(){EVP_MD_CTX_free(ctx);}
    bool init(){return ctx&&EVP_DigestInit_ex(ctx,EVP_sha256(),nullptr)==1;}
    bool update(const void*p,std::size_t n){return EVP_DigestUpdate(ctx,p,n)==1;}
    std::string finish() {
        unsigned char bytes[EVP_MAX_MD_SIZE];unsigned size=0;
        if(EVP_DigestFinal_ex(ctx,bytes,&size)!=1||size!=32)return {};
        char hex[65];static const char chars[]="0123456789abcdef";
        for(unsigned i=0;i<size;++i){hex[i*2]=chars[bytes[i]>>4];hex[i*2+1]=chars[bytes[i]&15];}
        hex[64]=0;return hex;
    }
};
bool write_all(int fd,const void*data,std::size_t len) {
    auto *p=static_cast<const unsigned char*>(data);
    while(len) {
        ssize_t n=write(fd,p,len);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)return false;
        p+=n;len-=static_cast<std::size_t>(n);
    }
    return true;
}
}
static bool install_direct(std::FILE*source,const std::string&data_root,const std::string&title,
                     const std::atomic<bool>&cancelled,Installed&out,std::string&error,ArchiveProgress *progress,
                     const std::string&version,bool local) {
    ArchivePlan plan;
    if(!inspect_archive(source,cancelled,plan,error,progress))return false;
    if(progress){progress->bytes=0;progress->total=plan.bytes;progress->phase=ArchivePhase::Extracting;}
    archive_trace("archive preflight passed\n");
    auto id=slug(plan.wrapper.empty()?title:plan.wrapper);
    if(!managed_id(id)||reserved(id)){error="Invalid D-Mod installation name";return false;}
    const auto mods=data_root+"/dmods",target=mods+"/"+id;
    if(data_root.empty()||data_root.front()!='/'||!dir_ok(data_root,false)||!dir_ok(mods,true)) {
        error="Cannot open D-Mod installation directory";return false;
    }
    Stage stage;
    auto lock=mods+"/.import-"+id+".lock";
    if(mkdir(lock.c_str(),0700)!=0){error="D-Mod installation busy";return false;}
    stage.lock=lock;
    if(!missing(target)){error="D-Mod already installed; no files replaced";return false;}
    static unsigned serial=0;
    for(unsigned attempt=0;attempt<64;++attempt){
        auto candidate=mods+"/.stage-"+id+"-"+std::to_string(++serial);
        if(mkdir(candidate.c_str(),0700)==0){stage.root=candidate;break;}
        if(errno!=EEXIST)break;
    }
    if(stage.root.empty()){error="Cannot create private D-Mod staging directory";return false;}
    std::map<std::string,ArchiveFile> expected;
    for(const auto&f:plan.files)expected.emplace(f.path,f);
    std::map<std::string,std::string> records; // lower-case sort, same as Setup ASCII paths
    TarReader reader;auto*a=reader.tar.a;
    if(!reader.open(source)){error="Cannot reopen verified archive";return false;}
    const std::string prefix=plan.wrapper.empty()?"":plan.wrapper+"/";
    archive_entry*entry=nullptr;int result;std::size_t count=0;
    char buffer[32768];
    while((result=archive_read_next_header(a,&entry))==ARCHIVE_OK) {
        if(cancelled.load()){error="Installation cancelled";return false;}
        const bool dir=archive_entry_filetype(entry)==AE_IFDIR;
        std::vector<std::string> parts;
        if(++count>max_entries||!supported_format(a)||
           (!dir&&archive_entry_filetype(entry)!=AE_IFREG)||archive_entry_symlink(entry)||
           archive_entry_hardlink(entry)||archive_entry_sparse_count(entry)>0||
           !path_parts(archive_entry_pathname(entry),dir,parts)){
            error="Archive changed after inspection";return false;
        }
        std::string name;
        for(const auto&p:parts){if(!name.empty())name+='/';name+=p;}
        if(dir||!begins(name,prefix)||protected_path(name.substr(prefix.size()))) {
            if(archive_read_data_skip(a)!=ARCHIVE_OK){error="Archive read failed";return false;}
            continue;
        }
        auto rel=name.substr(prefix.size());
        auto item=expected.find(rel);
        if(item==expected.end()||archive_entry_size(entry)<0||
           static_cast<std::uint64_t>(archive_entry_size(entry))!=item->second.bytes||
           records.count(lower(rel))||!stage.parents(rel)){
            error="Archive plan mismatch or staging directory error";return false;
        }
        const auto path=stage.root+"/"+rel;
        int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
        if(fd<0){error="Cannot create staged file";return false;}
        stage.files.push_back(path);
        Digest hash;bool ok=hash.init();std::uint64_t read=0;la_ssize_t n=0;
        while(ok&&(n=archive_read_data(a,buffer,sizeof(buffer)))>0) {
            read+=static_cast<std::uint64_t>(n);
            if(cancelled.load()||read>item->second.bytes||
               !write_all(fd,buffer,static_cast<std::size_t>(n))||
               !hash.update(buffer,static_cast<std::size_t>(n)))ok=false;
            if(ok&&progress)progress->bytes.fetch_add(static_cast<std::uint64_t>(n));
        }
        std::string digest=ok?hash.finish():std::string();
        if(close(fd)!=0)ok=false;
        if(!ok||n<0||read!=item->second.bytes||digest.empty()){
            error="Cancelled, truncated archive or write failure";return false;
        }
        records.emplace(lower(rel),digest+"\t"+std::to_string(read)+"\t"+rel+"\n");
    }
    if(result!=ARCHIVE_EOF||archive_read_close(a)!=ARCHIVE_OK||
       records.size()!=plan.files.size()||cancelled.load()) {
        error="Incomplete or cancelled D-Mod extraction";return false;
    }
    if(progress)progress->phase=ArchivePhase::Publishing;
    std::string name=display_title(title,id);
    if(local) {
        for(const auto&f:plan.files)if(lower(f.path)=="dmod.diz") {
            const auto metadata=metadata_title(stage.root+"/"+f.path);
            if(!metadata.empty())name=metadata;
            break;
        }
    }
    const auto v=display_title(version,"");
    if(!v.empty()&&lower(v)!="unknown"&&lower(name).find(lower(v))==std::string::npos) {
        const std::string suffix=(v[0]=='v'||v[0]=='V'?" ":" v")+v;
        if(suffix.size()<100)name=name.substr(0,100-suffix.size())+suffix;
    }
    const auto marker=stage.root+"/freedink-dmod-v1.txt";
    int fd=open(marker.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
    if(fd<0){error="Cannot create D-Mod manifest";return false;}
    stage.files.push_back(marker);
    std::string header="FDD1\n"+id+"\n"+name+"\nunknown\n"+std::to_string(records.size())+"\n"+std::to_string(plan.bytes)+"\n";
    bool ok=write_all(fd,header.data(),header.size());
    for(const auto&row:records)if(ok)ok=write_all(fd,row.second.data(),row.second.size());
    if(close(fd)!=0)ok=false;
    if(!ok||cancelled.load()||!missing(target)||rename(stage.root.c_str(),target.c_str())!=0) {
        error="Could not publish complete D-Mod installation";return false;
    }
    stage.published=true;
    out.id=id;out.title=name;out.path=target;out.bytes=plan.bytes;out.files=static_cast<unsigned>(records.size());
    error.clear();return true;
}
namespace {
// Some Dink Network downloads are a ZIP containing one traditional .dmod
// rather than the game files. Accept exactly one safe inner archive, bounded
// by the same compressed-file limit, with no recursive ZIP nesting.
struct WrappedArchive {
    std::string path,name;
    std::FILE *stream=nullptr;
    ~WrappedArchive(){if(stream)std::fclose(stream);if(!path.empty())unlink(path.c_str());}
};
bool unwrap_zip(std::FILE*source,const std::string&root,const std::atomic<bool>&cancelled,
                WrappedArchive&inner,std::string&error,ArchiveProgress*progress) {
    if(!source||cancelled.load()||std::fseek(source,0,SEEK_SET)!=0)return false;
    Reader reader;auto*a=reader.a;
    if(!a||archive_read_support_format_zip(a)!=ARCHIVE_OK||
       archive_read_open_fd(a,fileno(source),32768)!=ARCHIVE_OK)return false;
    archive_entry*entry=nullptr;
    if(archive_read_next_header(a,&entry)!=ARCHIVE_OK||
       (archive_format(a)&ARCHIVE_FORMAT_BASE_MASK)!=ARCHIVE_FORMAT_ZIP||
       archive_filter_code(a,0)!=ARCHIVE_FILTER_NONE)return false;
    std::vector<std::string> parts;
    const auto size=archive_entry_size(entry);
    if(archive_entry_filetype(entry)!=AE_IFREG||archive_entry_symlink(entry)||
       archive_entry_hardlink(entry)||archive_entry_sparse_count(entry)>0||
       !archive_entry_size_is_set(entry)||size<=0||static_cast<std::uint64_t>(size)>max_file||
       !path_parts(archive_entry_pathname(entry),false,parts)||parts.size()!=1||
       !(ends(lower(parts[0]),".dmod")||ends(lower(parts[0]),".tar.bz2"))) {
        error="ZIP must contain one .dmod or .tar.bz2 archive";return false;
    }
    inner.name=parts[0];
    if(root.empty()||root.front()!='/'||!dir_ok(root,false)){error="Cannot open D-Mod data directory";return false;}
    static unsigned serial=0;
    int fd=-1;
    for(unsigned attempt=0;attempt<64;++attempt) {
        const auto candidate=root+"/.unwrap-"+std::to_string(getpid())+"-"+std::to_string(++serial);
        fd=open(candidate.c_str(),O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW,0600);
        if(fd>=0){inner.path=candidate;break;}
        if(errno!=EEXIST)break;
    }
    if(fd<0){error="Cannot create ZIP staging file";return false;}
    inner.stream=fdopen(fd,"w+b");
    if(!inner.stream){close(fd);error="Cannot open ZIP staging stream";return false;}
    if(progress){progress->bytes=0;progress->total=0;progress->phase=ArchivePhase::Verifying;}
    char buffer[32768];std::uint64_t read=0;la_ssize_t n=0;
    while((n=archive_read_data(a,buffer,sizeof(buffer)))>0) {
        read+=static_cast<std::uint64_t>(n);
        if(cancelled.load()||read>static_cast<std::uint64_t>(size)||!write_all(fd,buffer,static_cast<std::size_t>(n))) {
            error="ZIP unpacking cancelled or failed";return false;
        }
        if(progress)progress->bytes.store(read);
    }
    if(n<0||read!=static_cast<std::uint64_t>(size)||
       archive_read_next_header(a,&entry)!=ARCHIVE_EOF||archive_read_close(a)!=ARCHIVE_OK) {
        error="ZIP must contain exactly one valid D-Mod archive";return false;
    }
    if(cancelled.load()||std::fseek(inner.stream,0,SEEK_SET)!=0){error="ZIP unpacking cancelled or failed";return false;}
    return true;
}
}
bool install_archive(std::FILE*source,const std::string&data_root,const std::string&title,
                     const std::atomic<bool>&cancelled,Installed&out,std::string&error,
                     ArchiveProgress*progress,const std::string&version,bool local) {
    if(!source||cancelled.load()||std::fseek(source,0,SEEK_SET)!=0){error="Archive unavailable or cancelled";return false;}
    // Identify a ZIP by its content, not an extension or a failed tar read.
    // The only supported ZIP use is a single traditional D-Mod container.
    const int fd=fileno(source);
    unsigned char magic[4]={};
    const auto n=read(fd,magic,sizeof(magic));
    if(lseek(fd,0,SEEK_SET)<0){error="Cannot rewind D-Mod archive";return false;}
    if(n<0){error="Cannot read D-Mod archive";return false;}
    const bool zip=n==4&&magic[0]=='P'&&magic[1]=='K'&&
        ((magic[2]==3&&magic[3]==4)||(magic[2]==5&&magic[3]==6)||(magic[2]==7&&magic[3]==8));
    if(!zip)return install_direct(source,data_root,title,cancelled,out,error,progress,version,local);
    WrappedArchive inner;
    error="ZIP must contain one .dmod or .tar.bz2 archive";
    if(!unwrap_zip(source,data_root,cancelled,inner,error,progress))return false;
    // No recursion: only a bzip2-compressed tar can be the inner archive.
    return install_direct(inner.stream,data_root,local?inner.name:title,cancelled,out,error,progress,version,local);
}
}
