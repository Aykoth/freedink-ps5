// Host regression for the actual PS5 extractor's path policy.
#include "asset_path.h"
#include <cassert>
#include <cstdio>
int main() {
    assert(ps5_asset_path_safe("graphics/inter/save/dir.ff"));
    assert(ps5_asset_path_safe("Graphics/Inter/SAVE/DIR.FF"));
    assert(ps5_asset_path_safe("graphics/inter/text-box/dir.ff"));
    for (const auto *path : {
            "save/local.dat", "saves/save2.dat", "save.dat", "Save7.DAT",
            "dmods/mod/story/main.d", "graphics/inter/save/save1.dat",
            "graphics/inter/save/saves/local.dat", "graphics/other/save/dir.ff",
            "graphics/inter/save/../bad.dat", "/graphics/inter/save/dir.ff",
            "graphics//inter/save/dir.ff", "graphics/inter/save/debug.txt",
            "graphics/inter/save/dir.ff.asset-pack.tmp"})
        assert(!ps5_asset_path_safe(path));
    puts("PASS: PS5 extractor permits save-machine graphics and protects saves");
}
