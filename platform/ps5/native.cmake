set(RUNTIME "${CMAKE_CURRENT_LIST_DIR}/runtime")
target_sources(freedink PRIVATE "${RUNTIME}/app_crt.cpp" "${RUNTIME}/allocator.cpp" "${RUNTIME}/keyboard.c" "${RUNTIME}/asset_pack.cpp")
set_property(TARGET freedink PROPERTY LINK_LIBRARIES "")
target_link_options(freedink PRIVATE -nostartfiles -nodefaultlibs -fPIE -pie -Wl,--build-id=none "-Wl,-T,${RUNTIME}/freedink-ps5-pie.ld" -Wl,--eh-frame-hdr "-Wl,--version-script=${RUNTIME}/app-symbols.map" -Wl,-e,_start -Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free,--wrap=posix_memalign,--wrap=strdup,--wrap=malloc_usable_size)
target_link_libraries(freedink PRIVATE -Wl,--no-as-needed "${CMAKE_SYSROOT}/lib/libkernel.so" -Wl,--as-needed -Wl,--start-group SDL2_image webpdemux webp m sharpyuv m SDL2_mixer SDL2_ttf freetype bz2 png16 minizip z SDL2_gfx SDL2 iconv SceSystemService SceUserService ScePad SceAudioOut samplerate SceVideoOut SceNet unwind c++abi c++ c -Wl,--end-group "${CMAKE_SYSROOT}/lib/libkernel_sys.so" SceLibcInternal SceNet)

if(FREEDINK_DMOD_ONLINE)
    target_link_libraries(freedink PRIVATE -Wl,--start-group curl psl ssl crypto archive lzma zstd bz2 z iconv c++ c -Wl,--end-group)
endif()
