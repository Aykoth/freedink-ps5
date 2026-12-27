# Building (0.9.0)

The release page offers `FreeDink-PS5-v0.9.0-Source.tar`: this repository plus the exact sources of every library in the program. Its README has the steps:

    freedink/scripts/build-from-source.sh /path/to/NEW_FOLDER

It needs Linux x86-64, Clang 18 for the game, Clang and LLVM 21 for the graphics driver, CMake, Ninja, Python 3 and git; `graphics/VERSIONS.json` lists the exact tools. No network and no game files are needed.

The engine is also in this repository alone, but it does not build for PS5 without the graphics package from that archive. The scripts in `packaging/ps5` belong to 0.8.0 and earlier.

Setup programs: see [QT-REBUILD.md](QT-REBUILD.md).
