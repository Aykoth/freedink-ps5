// SPDX-License-Identifier: GPL-3.0-or-later
#include "../online/dmod_store.h"
#include <cassert>
#include <cstdlib>
#include <fcntl.h>
#include <iostream>
#include <unistd.h>
static void create(const std::string&path) {
    int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL,0600);
    assert(fd>=0&&write(fd,"archive",7)==7&&close(fd)==0);
}
static bool capture(dmod::IncomingArchiveTicket&ticket,const std::string&root,const std::string&name) {
    int fd=open((root+"/incoming/"+name).c_str(),O_RDONLY|O_NOFOLLOW);
    assert(fd>=0);
    struct stat st={};assert(fstat(fd,&st)==0);
    const bool ok=ticket.remember(root,name,fd,st);
    assert(close(fd)==0);return ok;
}
int main(int argc,char**argv) {
    assert(argc==2);
    const std::string root=argv[1], incoming=root+"/incoming/",save=root+"/save.dat";
    assert(mkdir((root+"/incoming").c_str(),0700)==0);
    create(save);
    dmod::IncomingArchiveTicket ticket;
    std::string error;
    const auto file=incoming+"quest.dmod";
    create(file);
    assert(capture(ticket,root,"quest.dmod")&&ticket.available());
    // Cancellation/discarding the ticket never deletes the file.
    ticket.reset();assert(access(file.c_str(),F_OK)==0);
    assert(capture(ticket,root,"quest.dmod"));
    assert(ticket.erase(error)&&!ticket.available()&&access(file.c_str(),F_OK)!=0);
    assert(access(save.c_str(),F_OK)==0);
    create(file);
    assert(capture(ticket,root,"quest.dmod"));
    assert(rename(file.c_str(),(incoming+"old.dmod").c_str())==0);
    create(file);
    assert(!ticket.erase(error)&&access(file.c_str(),F_OK)==0);
    assert(capture(ticket,root,"quest.dmod"));
    assert(unlink(file.c_str())==0&&symlink(save.c_str(),file.c_str())==0);
    assert(!ticket.erase(error)&&access(save.c_str(),F_OK)==0);
    struct stat link_info={};assert(lstat(file.c_str(),&link_info)==0&&S_ISLNK(link_info.st_mode));
    assert(unlink(file.c_str())==0&&link(save.c_str(),file.c_str())==0);
    assert(!capture(ticket,root,"quest.dmod")&&!ticket.available());
    assert(unlink(file.c_str())==0);
    create(file);assert(capture(ticket,root,"quest.dmod"));
    int fd=open(file.c_str(),O_WRONLY|O_APPEND);assert(fd>=0&&write(fd,"x",1)==1&&close(fd)==0);
    assert(!ticket.erase(error)&&access(file.c_str(),F_OK)==0);
    fd=open(file.c_str(),O_RDONLY);assert(fd>=0);
    struct stat before={};assert(fstat(fd,&before)==0);
    assert(!ticket.remember(root,"../save.dat",fd,before));
    assert(close(fd)==0&&access(save.c_str(),F_OK)==0);
    // Replacing the incoming directory must not redirect the delete.
    assert(capture(ticket,root,"quest.dmod"));
    assert(rename((root+"/incoming").c_str(),(root+"/incoming-old").c_str())==0);
    assert(mkdir((root+"/incoming").c_str(),0700)==0);
    create(file);
    assert(!ticket.erase(error)&&access(file.c_str(),F_OK)==0);
    assert(access((root+"/incoming-old/quest.dmod").c_str(),F_OK)==0);
    std::cout<<"D-Mod deletion ticket tests passed (delete, cancel, replacement, links, modification, traversal, directory replacement)\n";
}
