// SPDX-License-Identifier: GPL-3.0-or-later
#include "dmod_catalog.h"
#include <algorithm>
#include <set>

namespace dmod {
namespace {
std::string lower(std::string s) {
    for (char &c : s) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    return s;
}
bool begins(const std::string &s, const std::string &prefix) {
    return s.compare(0, prefix.size(), prefix) == 0;
}
bool ends(const std::string &s, const std::string &suffix) {
    return s.size() >= suffix.size() && s.compare(s.size()-suffix.size(),suffix.size(),suffix)==0;
}
std::vector<std::string> split(const std::string &s, char separator) {
    std::vector<std::string> result;
    std::size_t pos=0;
    while (true) {
        const auto end=s.find(separator,pos);
        result.push_back(s.substr(pos,end==std::string::npos?end:end-pos));
        if (end==std::string::npos) break;
        pos=end+1;
    }
    return result;
}
// Fixed-point decimal, no exponents, signs, NaN or locale dependence.
bool decimal(const std::string &s, unsigned places, std::uint64_t limit, std::uint64_t &out) {
    if (s.empty() || s.size()>20) return false;
    std::uint64_t n=0;
    unsigned frac=0, whole=0;
    bool point=false;
    for (char c:s) {
        if (c=='.' && !point && whole) {point=true; continue;}
        if (c<'0'||c>'9'||(point && ++frac>places)) return false;
        if (!point) ++whole;
        if (n>limit/10 || (n==limit/10 && static_cast<unsigned>(c-'0')>limit%10)) return false;
        n=n*10+static_cast<unsigned>(c-'0');
    }
    if (!whole || (point && !frac)) return false;
    while (frac++<places) {
        if (n>limit/10) return false;
        n*=10;
    }
    if (n>limit) return false;
    out=n; return true;
}
bool valid_date(const std::string &s) {
    if (s.size()!=10||s[4]!='-'||s[7]!='-') return false;
    for (std::size_t i=0;i<s.size();++i)
        if (i!=4&&i!=7&&(s[i]<'0'||s[i]>'9')) return false;
    unsigned month=(s[5]-'0')*10+s[6]-'0', day=(s[8]-'0')*10+s[9]-'0';
    return month>=1&&month<=12&&day>=1&&day<=31;
}
// The existing native bitmap font supports printable ASCII. Don't let
// remote titles embed Dink text color commands or control sequences.
std::string label(const std::string &s,std::size_t cap) {
    std::string result;
    for (unsigned char c:s) {
        if (result.size()==cap) break;
        if (c>=32&&c<127&&c!='`') result+=static_cast<char>(c);
        else if (c>=192) result+='?';
        else if (c<32||c==127||c=='`') result+=' ';
    }
    return result;
}
}

bool download_url(const std::string &input,std::string &https_url) {
    if (input.size()>512) return false;
    std::string path;
    for (const char *prefix: {"http://dinknetwork.com", "https://dinknetwork.com",
                              "http://www.dinknetwork.com", "https://www.dinknetwork.com"}) {
        if (begins(input,std::string(prefix)+"/download/")) {
            path=input.substr(std::string(prefix).size());
            break;
        }
    }
    if (path.empty()||!ends(path,".dmod")) return false;
    // No query, fragment, credentials, encoded separators or traversal.
    // All 396 observed package URLs use plain ASCII components.
    for (const auto &part:split(path.substr(1),'/')) {
        if (part.empty()||part=="."||part=="..") return false;
        for (char c:part)
            if (!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||
                  c=='_'||c=='-'||c=='.'||c=='+')) return false;
    }
    https_url="https://dinknetwork.com"+path;
    return true;
}

bool parse_catalog(const std::string &response,std::vector<CatalogEntry>&out,std::string&error) {
    if (response.empty()||response.size()>max_catalog_bytes||response.find('\0')!=std::string::npos) {
        error="Invalid catalog size or content"; return false;
    }
    std::vector<CatalogEntry> result;
    std::set<std::string> urls;
    std::size_t pos=0,line_no=0;
    while (pos<response.size()) {
        auto end=response.find('\n',pos);
        auto line=response.substr(pos,end==std::string::npos?end:end-pos);
        pos=end==std::string::npos?response.size():end+1;
        ++line_no;
        if (!line.empty()&&line.back()=='\r') line.pop_back();
        if (line_no==1) {
            if (line!="Title|URL|Author|Size|Rating|Description|Version|Last Updated|Thumbnail") {
                error="Unrecognized catalog format"; return false;
            }
            continue;
        }
        if (line.empty()) continue;
        if (result.size()>=max_catalog_entries||line.size()>4096) {
            error="Catalog entry limit exceeded"; return false;
        }
        auto fields=split(line,'|');
        CatalogEntry e;
        std::uint64_t rating=0;
        if (fields.size()!=9||fields[0].empty()||!download_url(fields[1],e.url)||
            !decimal(fields[3],6,max_download_bytes,e.bytes)||(!fields[4].empty()&&!decimal(fields[4],1,100,rating))||
            !valid_date(fields[7])||!urls.insert(e.url).second) {
            error="Invalid or duplicate catalog entry at line "+std::to_string(line_no); return false;
        }
        e.title=label(fields[0],100); e.author=label(fields[2],160);
        e.description=label(fields[5],512); e.version=label(fields[6],40);
        e.updated=fields[7]; e.rating_tenths=static_cast<unsigned>(rating); e.rated=!fields[4].empty();
        if (e.title.find_first_not_of(' ')==std::string::npos) {
            error="Catalog entry has no readable title";return false;
        }
        result.push_back(e);
    }
    if (result.empty()) {error="Catalog is empty";return false;}
    out.swap(result);error.clear();return true;
}

std::vector<std::size_t> filter_catalog(const std::vector<CatalogEntry>& entries,
                                        const std::string& query,Sort sort) {
    const auto key=lower(query);
    std::vector<std::size_t> result;
    for (std::size_t i=0;i<entries.size();++i)
        if (key.empty()||lower(entries[i].title).find(key)!=std::string::npos||
            lower(entries[i].author).find(key)!=std::string::npos) result.push_back(i);
    std::sort(result.begin(),result.end(),[&](std::size_t a,std::size_t b) {
        const auto &x=entries[a], &y=entries[b];
        if (sort==Sort::Newest&&x.updated!=y.updated) return x.updated>y.updated;
        if (sort==Sort::Rating&&x.rated!=y.rated) return x.rated;
        if (sort==Sort::Rating&&x.rating_tenths!=y.rating_tenths) return x.rating_tenths>y.rating_tenths;
        const auto lx=lower(x.title),ly=lower(y.title);
        if (lx!=ly) return lx<ly;
        return x.url<y.url;
    });
    return result;
}
}
