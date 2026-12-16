// SPDX-License-Identifier: GPL-3.0-or-later
#include "../engine/ps5_save_paths.h"
#include "../engine/ps5_regular_file.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <unistd.h>
extern "C" int __real_fstat(int,struct stat*);
extern "C" int __wrap_fstat(int fd,struct stat *st) {
    int rc=__real_fstat(fd,st);
    if(rc==0&&S_ISREG(st->st_mode)&&st->st_nlink==1)st->st_nlink=0;
    return rc;
}
int main(int argc,char**argv) {
    assert(argc==2);
    struct stat probe={};probe.st_mode=S_IFREG|0600;
    assert(!ps5_regular_file(probe,false)&&ps5_regular_file(probe,true));
    probe.st_nlink=2;assert(!ps5_regular_file(probe,true));
    probe.st_mode=S_IFDIR|0700;probe.st_nlink=0;assert(!ps5_regular_file(probe,true));
    std::string root=argv[1];
    assert(mkdir((root+"/dink").c_str(),0700)==0);
    assert(mkdir((root+"/dmods").c_str(),0700)==0);
    assert(mkdir((root+"/dmods/island").c_str(),0700)==0);
    Ps5SaveScope campaign,mod;
    assert(campaign.configure(root.c_str(),(root+"/dink").c_str()));
    assert(mod.configure(root.c_str(),(root+"/dmods/island").c_str()));
    assert(campaign.write_slot(1,"campaign",8));
    assert(mod.write_slot(1,"island",6));
    char out[16];size_t n=0;
    assert(mod.read_slot(1,out,sizeof(out),n)&&n==6&&!memcmp(out,"island",6));
    assert(mod.fopen_slot(1,"rb+") == nullptr);
    FILE *f=mod.fopen_slot(1,"rb");assert(f&&fclose(f)==0);
    assert(mod.write_slot(1,"new",3));
    assert(campaign.read_slot(1,out,sizeof(out),n)&&n==8&&!memcmp(out,"campaign",8));
    assert(link((campaign.directory()+"/save1.dat").c_str(),(mod.directory()+"/save2.dat").c_str())==0);
    assert(!mod.write_slot(2,"oops",4)&&!mod.read_slot(2,out,sizeof(out),n));
    assert(campaign.read_slot(1,out,sizeof(out),n)&&n==8&&!memcmp(out,"campaign",8));
    puts("PASS: PS5 zero-link metadata compatibility, atomic writes, known hardlink rejected");
}
