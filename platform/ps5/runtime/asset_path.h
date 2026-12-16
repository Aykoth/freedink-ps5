// FreeDink PS5 campaign archive path policy.
#pragma once
#include <cctype>
#include <string>

inline bool ps5_asset_path_safe(const std::string &s) {
    if (s.empty() || s.size() > 512 || s[0] == '/' ||
        s.find('\\') != std::string::npos || s.find(':') != std::string::npos)
        return false;
    std::string prefix;
    size_t p = 0;
    while (p < s.size()) {
        size_t e = s.find('/', p);
        std::string component = s.substr(p, e-p);
        if (component.empty() || component == "." || component == "..")
            return false;
        for (char &c : component) {
            if (static_cast<unsigned char>(c) < 32) return false;
            c = std::tolower(static_cast<unsigned char>(c));
        }
        if (!prefix.empty()) prefix += '/';
        prefix += component;
        // The save-machine is a shipped graphic, not user save data.
        if (!(component == "save" && prefix == "graphics/inter/save")) {
            if (component == "save" || component == "saves" ||
                component == "dmods" || component == "debug.txt" ||
                (component.size() >= 15 && component.compare(component.size()-15,15,".asset-pack.tmp") == 0) ||
                (component.size() >= 8 && component.compare(0,4,"save") == 0 &&
                 component.compare(component.size()-4,4,".dat") == 0))
                return false;
        }
        if (e == std::string::npos) break;
        p = e+1;
    }
    return true;
}
