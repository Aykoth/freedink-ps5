# Building

Validated host: Ubuntu x86-64, CMake 4.2, PS5 Payload SDK installed at /opt/ps5-payload-sdk. Host requirements: Git, CMake (project minimum 3.16), make, Ninja, C/C++ compiler, Python 3, pkg-config, SHA-256 utilities. The SDK must provide prospero-clang/clang++, target sysroot and homebrew libraries. SDK acquisition and exact package versions still require a clean-host reproduction audit.

Target libraries: SDL2, SDL2_image, SDL2_mixer, SDL2_ttf, SDL2_gfx, WebP/demux/sharpyuv, FreeType, bzip2, PNG, zlib, iconv, libsamplerate, C/C++ runtime and SDK system-service, user-service, pad, audio-out, video-out, network and kernel stubs. Use PS5 target builds, not Ubuntu SDL libraries.

## Native reference tool

Reference: https://github.com/kvaps/syobon-action-ps5.git at 946936228f626412be6e962f563b10544cffe2be. Clone beside this repository, check out that revision, and apply platform/ps5/patches/syobon-weak-imports.patch from the reference root using git apply with the absolute patch path. Build its host tools using tools/build-host-tools.sh and generate the clean-room libc.prx with make libc. Follow its dependency setup documentation. Verify runtime/libc.prx against runtime/libc.prx.sha256. These dependency setup steps have not yet been independently replayed on a fresh host.

## Build

From this repository run `bash packaging/ps5/build-native.sh`. Override PS5_PAYLOAD_SDK, SYOBON_ROOT, FREEDINK_BUILD_DIR or JOBS as needed. Default output is build/rc1-clean/eboot.bin. The script compiles, converts, signs and inspects the executable. No original game data is needed for compilation.

To assemble the application folder, provide your own authorized icon0.png, pic0.dds and pic1.dds in a local artwork directory, then run `FREEDINK_ARTWORK=/path/to/artwork bash packaging/ps5/package.sh`. Set FREEDINK_EBOOT if using a nondefault build directory. The packaging script validates metadata and the runtime and creates dist/PPSA89215. Artwork is not distributed here. The application folder is the validated deployment format; FFPKG/UFS2 is future work.

Observed target toolchain: clang 21.1.8; SDL2 2.30.12, SDL2_image 2.8.2, SDL2_mixer 2.8.0, SDL2_ttf 2.22.0, SDL2_gfx 1.0.2. The reference host tool requires C++20 and its prepared zlib dependency; follow the reference setup before invoking its build script.
