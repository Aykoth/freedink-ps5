// SPDX-License-Identifier: GPL-3.0-or-later
#include "ps5_save_paths.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

static void dir(const std::string &path) {
    assert(mkdir(path.c_str(),0700)==0);
}
static void expect(const Ps5SaveScope &scope,int slot,const char *value) {
    char bytes[128]={};
    size_t len=0;
    assert(scope.read_slot(slot,bytes,sizeof(bytes),len));
    assert(len==strlen(value) && !memcmp(bytes,value,len));
}
static void put(const Ps5SaveScope &scope,int slot,const char *value) {
    assert(scope.write_slot(slot,value,strlen(value)));
}
static bool exists(const std::string &path) {
    struct stat st;
    return lstat(path.c_str(),&st)==0;
}
int main(int argc,char **argv) {
    assert(argc==2);
    const std::string root=argv[1];
    const auto base=root+"/dink",mods=root+"/dmods";
    dir(base);dir(base+"/saves");dir(mods);dir(mods+"/alpha");dir(mods+"/beta");
    // Existing campaign data written before the new resolver is configured.
    FILE *f=fopen((base+"/saves/save1.dat").c_str(),"wb");
    assert(f && fwrite("legacy-campaign",1,15,f)==15 && fclose(f)==0);

    // Base scope selection must not require a new filesystem probe. The
    // native paths_init already validated the campaign; a D-Mod still
    // needs a verified directory before it can acquire a save namespace.
    Ps5SaveScope early;
    const std::string deferred=root+"/not-created";
    assert(early.configure(deferred.c_str(),(deferred+"/dink").c_str()));
    assert(early.is_base() && !exists(deferred));
    assert(!early.configure(deferred.c_str(),(deferred+"/dmods/alpha").c_str()));
    assert(!early.ready());

    Ps5SaveScope campaign,a,b;
    assert(campaign.configure(root.c_str(),base.c_str()) && campaign.is_base());
    assert(campaign.directory()==base+"/saves");
    expect(campaign,1,"legacy-campaign");
    put(campaign,2,"spare-slot");
    expect(campaign,2,"spare-slot");
    expect(campaign,1,"legacy-campaign");
    puts("PASS: probe-free base startup and legacy campaign writer");
    assert(a.configure(root.c_str(),(mods+"/alpha").c_str()) && !a.is_base());
    assert(b.configure(root.c_str(),(mods+"/beta").c_str()) && !b.is_base());
    assert(a.directory()==root+"/dmod-saves/installed/alpha");
    assert(b.directory()==root+"/dmod-saves/installed/beta");
    char buffer[64];size_t len=0;
    struct stat info;
    assert(!a.read_slot(1,buffer,sizeof(buffer),len));
    assert(!a.stat_slot(1,info) && !a.fopen_slot(1,"rb"));
    assert(!exists(root+"/dmod-saves")); // read-only probes create nothing
    put(a,1,"mod-alpha");
    put(b,1,"mod-beta");
    expect(campaign,1,"legacy-campaign");expect(a,1,"mod-alpha");expect(b,1,"mod-beta");
    assert(a.stat_slot(1,info) && info.st_size==9);
    puts("PASS: legacy base save preserved; two mods can use the same slot without collisions");

    // The script/metadata fopen path is the same namespace as buffered IO.
    f=a.fopen_slot(1,"rb+");
    assert(f && fputc('A',f)!=EOF && fclose(f)==0);
    expect(a,1,"Aod-alpha");expect(b,1,"mod-beta");expect(campaign,1,"legacy-campaign");
    f=b.fopen_slot(1,"rb");
    assert(f && fgetc(f)=='m' && fclose(f)==0);
    put(a,1,"alpha-replacement");
    expect(a,1,"alpha-replacement");expect(b,1,"mod-beta");
    put(a,0,"script slot zero");expect(a,0,"script slot zero");
    assert(!a.write_slot(-1,"invalid",7) && !a.fopen_slot(-1,"rb"));
    puts("PASS: metadata reads/writes, atomic replacement, script slot zero and invalid slot handling");

    // Same basename under separate full paths cannot collide. Aliases of
    // the same external installation retain the same save namespace.
    dir(root+"/outside-a");dir(root+"/outside-b");
    dir(root+"/outside-a/same");dir(root+"/outside-b/same");
    Ps5SaveScope ext1,ext2,alias;
    assert(ext1.configure(root.c_str(),(root+"/outside-a/same").c_str()));
    assert(ext2.configure(root.c_str(),(root+"/outside-b/same").c_str()));
    assert(ext1.directory()!=ext2.directory());
    assert(alias.configure(root.c_str(),(root+"/outside-a/../outside-a/same/").c_str()));
    assert(alias.directory()==ext1.directory());
    put(ext1,1,"external-one");put(ext2,1,"external-two");
    expect(alias,1,"external-one");expect(ext2,1,"external-two");
    assert(symlink(base.c_str(),(mods+"/alias-base").c_str())==0);
    assert(!alias.configure(root.c_str(),(mods+"/alias-base").c_str()) && !alias.ready());
    assert(!alias.write_slot(1,"oops",4));
    assert(!alias.configure(root.c_str(),(base+"/saves").c_str()));
    expect(campaign,1,"legacy-campaign");
    puts("PASS: canonical external identity, identical basenames, base aliases fail closed");

    // Malicious linked files/directories must not be followed into the
    // campaign. Missing/invalid namespaces never fall back.
    assert(symlink((base+"/saves/save1.dat").c_str(),(a.directory()+"/save2.dat").c_str())==0);
    assert(!a.read_slot(2,buffer,sizeof(buffer),len) && !a.fopen_slot(2,"rb+"));
    assert(!a.write_slot(2,"bad",3));
    assert(link((base+"/saves/save1.dat").c_str(),(a.directory()+"/save3.dat").c_str())==0);
    assert(!a.read_slot(3,buffer,sizeof(buffer),len) && !a.write_slot(3,"bad",3));
    dir(mods+"/linked");
    Ps5SaveScope linked;
    assert(linked.configure(root.c_str(),(mods+"/linked").c_str()));
    assert(symlink((base+"/saves").c_str(),linked.directory().c_str())==0);
    assert(!linked.write_slot(1,"bad",3) && !linked.fopen_slot(1,"rb"));
    expect(campaign,1,"legacy-campaign");
    puts("PASS: symlink and hardlink guards protect campaign saves");

    // Existing temp file is not truncated. A failed write cannot change
    // the previously committed slot.
    const std::string stale=a.directory()+"/save1.dat.tmp";
    f=fopen(stale.c_str(),"wb");assert(f && fputc('X',f)!=EOF && fclose(f)==0);
    put(a,1,"new-alpha");
    f=fopen(stale.c_str(),"rb");assert(f && fgetc(f)=='X' && fclose(f)==0);
    assert(!a.write_slot(1,nullptr,1) && !a.write_slot(1,"",0));
    expect(a,1,"new-alpha");
    a.clear();
    assert(!a.read_slot(1,buffer,sizeof(buffer),len) && !a.write_slot(1,"bad",3));
    assert(a.configure(root.c_str(),(mods+"/alpha").c_str()));
    expect(a,1,"new-alpha");expect(b,1,"mod-beta");expect(campaign,1,"legacy-campaign");
    puts("PASS: stale temp kept intact, failed writes preserve prior data, namespace survives restart");
}
