// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_http.h"
#include <curl/curl.h>
#include <limits>
#ifdef FREEDINK_PS5
#include "../runtime/console_curl.h"
#include <netdb.h>
#include <arpa/inet.h>
#include <netinet/in.h>
static int native_socket(void*,curl_socket_t fd,curlsocktype) {
    return console_curl_nonblocking(fd)==0?CURL_SOCKOPT_OK:CURL_SOCKOPT_ERROR;
}
#endif
namespace dmod {
namespace {
struct Sink {
    std::string *memory;
    std::FILE *file;
    std::uint64_t limit;
    std::uint64_t written;
    TransferProgress *progress;
};
size_t write_data(char *data,size_t size,size_t count,void *opaque) {
    auto &sink=*static_cast<Sink*>(opaque);
    if (size&&count>std::numeric_limits<size_t>::max()/size) return 0;
    size_t n=size*count;
    if (sink.progress->cancelled.load()||n>sink.limit-sink.written) return 0;
    if (sink.file) {
        if (std::fwrite(data,1,n,sink.file)!=n) return 0;
    } else {
        try {sink.memory->append(data,n);} catch (...) {return 0;}
    }
    sink.written+=n;sink.progress->received.store(sink.written);return n;
}
int transfer_progress(void *opaque,curl_off_t total,curl_off_t now,curl_off_t,curl_off_t) {
    auto &sink=*static_cast<Sink*>(opaque);
    if(total>0) sink.progress->total.store(static_cast<std::uint64_t>(total));
    return sink.progress->cancelled.load()||(total>0&&static_cast<std::uint64_t>(total)>sink.limit)||
        (now>0&&static_cast<std::uint64_t>(now)>sink.limit);
}
bool request(const std::string &url,const std::string &ca,Sink &sink,std::string &error) {
    if (ca.empty()) {error="TLS CA bundle is required";return false;}
    if (sink.progress->cancelled.load()) {error="Transfer cancelled";return false;}
    sink.progress->received.store(0);sink.progress->total.store(0);
    std::FILE *cert=std::fopen(ca.c_str(),"rb");
    if(!cert) {error="CA bundle unreadable";return false;}
    std::fclose(cert);
    CURL *curl=curl_easy_init();
    if (!curl) {error="Cannot initialize HTTPS";return false;}
    bool ok=true;
    // Check every option; never proceed if the security policy cannot be set.
#define SET_OPTION(option,value) do { CURLcode rc=curl_easy_setopt(curl,option,value); if(rc!=CURLE_OK) { error=std::string(#option)+": "+curl_easy_strerror(rc); curl_easy_cleanup(curl); return false; } } while(0)
    char detail[CURL_ERROR_SIZE]={};
    SET_OPTION(CURLOPT_ERRORBUFFER,detail);
    SET_OPTION(CURLOPT_URL,url.c_str());
    SET_OPTION(CURLOPT_CAINFO,ca.c_str());
    SET_OPTION(CURLOPT_SSL_VERIFYPEER,1L);
    SET_OPTION(CURLOPT_SSL_VERIFYHOST,2L);
    SET_OPTION(CURLOPT_SSLVERSION,static_cast<long>(CURL_SSLVERSION_TLSv1_2));
    SET_OPTION(CURLOPT_PROTOCOLS_STR,"https");
    SET_OPTION(CURLOPT_REDIR_PROTOCOLS_STR,"https");
    SET_OPTION(CURLOPT_FOLLOWLOCATION,0L);
    SET_OPTION(CURLOPT_PROXY,"");
    SET_OPTION(CURLOPT_FAILONERROR,1L);
    SET_OPTION(CURLOPT_NOSIGNAL,1L);
#ifdef FREEDINK_PS5
    SET_OPTION(CURLOPT_SOCKOPTFUNCTION,native_socket);
    SET_OPTION(CURLOPT_IPRESOLVE,static_cast<long>(CURL_IPRESOLVE_V4));
#endif
    SET_OPTION(CURLOPT_CONNECTTIMEOUT,15L);
    SET_OPTION(CURLOPT_TIMEOUT,1800L);
    SET_OPTION(CURLOPT_LOW_SPEED_LIMIT,256L);
    SET_OPTION(CURLOPT_LOW_SPEED_TIME,30L);
    SET_OPTION(CURLOPT_MAXFILESIZE_LARGE,static_cast<curl_off_t>(sink.limit));
    SET_OPTION(CURLOPT_USERAGENT,"GNU-FreeDink-PS5/1.0.0");
    SET_OPTION(CURLOPT_WRITEFUNCTION,write_data);
    SET_OPTION(CURLOPT_WRITEDATA,&sink);
    SET_OPTION(CURLOPT_NOPROGRESS,0L);
    SET_OPTION(CURLOPT_XFERINFOFUNCTION,transfer_progress);
    SET_OPTION(CURLOPT_XFERINFODATA,&sink);
#undef SET_OPTION
#ifdef FREEDINK_PS5
    // Resolve on the existing SDL worker, not libcurl's nested resolver thread.
    const auto end=url.find('/',8);
    const std::string host=url.substr(8,end==std::string::npos?end:end-8);
    struct addrinfo hints={},*addresses=nullptr;
    hints.ai_family=AF_INET;hints.ai_socktype=SOCK_STREAM;
    int dns=getaddrinfo(host.c_str(),"443",&hints,&addresses);
    char ip[INET_ADDRSTRLEN]={};
    if(dns!=0||!addresses||!inet_ntop(AF_INET,&reinterpret_cast<struct sockaddr_in*>(addresses->ai_addr)->sin_addr,ip,sizeof(ip))) {
        if(addresses)freeaddrinfo(addresses);
        curl_easy_cleanup(curl);error="Native DNS failed: "+std::to_string(dns);return false;
    }
    freeaddrinfo(addresses);
    const std::string mapping=host+":443:"+ip;
    curl_slist *resolved=curl_slist_append(nullptr,mapping.c_str());
    if(!resolved||curl_easy_setopt(curl,CURLOPT_RESOLVE,resolved)!=CURLE_OK){
        curl_easy_cleanup(curl);curl_slist_free_all(resolved);error="Cannot configure native DNS result";return false;
    }
#endif
    CURLcode code=ok?curl_easy_perform(curl):CURLE_FAILED_INIT;
    long status=0;
    if(curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&status)!=CURLE_OK) ok=false;
    curl_easy_cleanup(curl);
#ifdef FREEDINK_PS5
    curl_slist_free_all(resolved);
#endif
    if(sink.progress->cancelled.load()) {error="Transfer cancelled";return false;}
    if(!ok||code!=CURLE_OK||status!=200||!sink.written) {
        error=std::string("HTTPS transfer failed: ")+curl_easy_strerror(code)+
              " (HTTP "+std::to_string(status)+")";
        if(detail[0]) error+=std::string(": ")+detail;
        return false;
    }
    error.clear();return true;
}
}
HttpSession::HttpSession(const std::string&ca_bundle):ca_(ca_bundle),
    initialized_(!ca_.empty()&&curl_global_init(CURL_GLOBAL_DEFAULT)==CURLE_OK) {}
HttpSession::~HttpSession() {if(initialized_) curl_global_cleanup();}
bool HttpSession::catalog(std::vector<CatalogEntry>&out,TransferProgress&progress,std::string&error) {
    if(!initialized_) {error="HTTPS not initialized or CA bundle missing";return false;}
    std::string response;
    Sink sink{&response,nullptr,max_catalog_bytes,0,&progress};
    return request(catalog_url,ca_,sink,error)&&parse_catalog(response,out,error);
}
bool HttpSession::download(const CatalogEntry&entry,std::FILE*stage,
                           TransferProgress&progress,std::string&error) {
    if(!initialized_) {error="HTTPS not initialized or CA bundle missing";return false;}
    std::string url;
    if(!stage||!download_url(entry.url,url)||entry.bytes>max_download_bytes) {
        error="Invalid download request";return false;
    }
    Sink sink{nullptr,stage,entry.bytes?entry.bytes:max_download_bytes,0,&progress};
    if(!request(url,ca_,sink,error)) return false;
    if((entry.bytes&&entry.bytes!=sink.written)||std::fflush(stage)!=0||std::ferror(stage)) {
        error="Package size changed or staging write failed";return false;
    }
    return true;
}
}
