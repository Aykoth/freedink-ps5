cmake_minimum_required(VERSION 3.16)
project(freedink C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_CXX_STANDARD 11)
add_definitions(-DHAVE_CONFIG_H)
add_compile_options(-fpermissive -Wno-writable-strings)

set(FREEDINK_PSG "" CACHE PATH "Output of scripts/build-deps.sh: build PS5 objects for the shared graphics package")
option(FREEDINK_ACCELERATED "Use an accelerated SDL renderer" OFF)
if(FREEDINK_PSG)
    set(FREEDINK_ACCELERATED ON)
    set(SDL2_INCLUDE_DIRS ${FREEDINK_PSG}/psg/sdl2/include/SDL2 ${FREEDINK_PSG}/prefix/include/SDL2
        ${FREEDINK_PSG}/prefix/include/freetype2 ${FREEDINK_PSG}/prefix/include)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(SDL2 REQUIRED sdl2 SDL2_image SDL2_mixer SDL2_ttf SDL2_gfx)
endif()

file(GLOB ALL_SRC "src/*.c" "src/*.cpp" "ps5_stubs/*.cpp")
list(FILTER ALL_SRC EXCLUDE REGEX "[^/]*([Ff]ree[Dd]inkedit|[Tt]est|SDL_android_main|GL2)[^/]*\\.(c|cpp)$")

option(FREEDINK_NATIVE_PS5 "Build native PS5 application" OFF)
set(FREEDINK_STORAGE "/data" CACHE STRING "PS5 storage mount: auto (looks on every drive), /data, /mnt/ext1, or /mnt/usb0..7")
if(NOT FREEDINK_STORAGE MATCHES "^(auto|/data|/mnt/ext1|/mnt/usb[0-7])$")
    message(FATAL_ERROR "Unsupported PS5 storage mount: ${FREEDINK_STORAGE}")
endif()

option(FREEDINK_HD_INTERFACE "Enable experimental HD pause interface" OFF)
option(FREEDINK_DMOD_ONLINE "Enable experimental in-game catalog and downloads" OFF)
option(FREEDINK_DMOD_SELECTOR "Enable experimental D-Mod startup selector" OFF)
option(FREEDINK_HEART_TRACE "Enable bounded PS5 heart rendering diagnostics" OFF)
if(FREEDINK_HEART_TRACE AND NOT FREEDINK_NATIVE_PS5)
    message(FATAL_ERROR "FREEDINK_HEART_TRACE requires FREEDINK_NATIVE_PS5")
endif()
if(FREEDINK_NATIVE_PS5)
    file(GLOB PS5_ENGINE CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/platform/ps5/engine/*.cpp")
    if(NOT FREEDINK_HD_INTERFACE)
        list(FILTER PS5_ENGINE EXCLUDE REGEX "/(hd_resources|hd_pause|hd_title)\\.cpp$")
    endif()
    foreach(override IN LISTS PS5_ENGINE)
        get_filename_component(name "${override}" NAME)
        list(REMOVE_ITEM ALL_SRC "${CMAKE_SOURCE_DIR}/src/${name}")
    endforeach()
    list(APPEND ALL_SRC ${PS5_ENGINE})
endif()
if(FREEDINK_PSG)
    # Objects only: the package's build-title.py links them.
    add_library(freedink OBJECT ${ALL_SRC})
    target_compile_definitions(freedink PRIVATE FREEDINK_PSG_RUNTIME=1 SDL_MAIN_HANDLED=1)
    target_compile_options(freedink PRIVATE -fPIC -ffunction-sections -fdata-sections
        # The PS5 target turns both off by default; the original build's wrapper turned them on.
        $<$<COMPILE_LANGUAGE:CXX>:-frtti> $<$<COMPILE_LANGUAGE:CXX>:-fexceptions>)
else()
    add_executable(freedink ${ALL_SRC})
endif()
if(FREEDINK_ACCELERATED)
    target_compile_definitions(freedink PRIVATE FREEDINK_ACCELERATED=1)
endif()
target_compile_definitions(freedink PRIVATE FREEDINK_PS5=1)
if(FREEDINK_NATIVE_PS5 OR FREEDINK_HOST_QUALIFICATION)
    target_compile_definitions(freedink PRIVATE FREEDINK_PS5_AUDIO_OWNERSHIP=1)
endif()
if(FREEDINK_NATIVE_PS5)
    if(FREEDINK_STORAGE STREQUAL "auto")
        target_compile_definitions(freedink PRIVATE FREEDINK_FIND_STORAGE=1)
    else()
        target_compile_definitions(freedink PRIVATE FREEDINK_DATA_ROOT="${FREEDINK_STORAGE}/freedink")
    endif()
endif()
if(FREEDINK_NATIVE_PS5 AND FREEDINK_HD_INTERFACE)
    target_include_directories(freedink PRIVATE ${CMAKE_SOURCE_DIR}/platform/ps5/engine)
    target_compile_definitions(freedink PRIVATE FREEDINK_HD_INTERFACE=1)
endif()
if(FREEDINK_HEART_TRACE)
    target_compile_definitions(freedink PRIVATE FREEDINK_HEART_TRACE=1)
endif()
if(FREEDINK_DMOD_SELECTOR)
    if(NOT FREEDINK_NATIVE_PS5 OR NOT FREEDINK_HD_INTERFACE)
        message(FATAL_ERROR "D-Mod selector requires native PS5 HD interface")
    endif()
    target_sources(freedink PRIVATE platform/ps5/online/dmod_store.cpp platform/ps5/online/dmod_selector.cpp)
    target_compile_definitions(freedink PRIVATE FREEDINK_DMOD_SELECTOR=1)
endif()
if(FREEDINK_DMOD_ONLINE)
    if(NOT FREEDINK_DMOD_SELECTOR)
        message(FATAL_ERROR "Online D-Mods require the D-Mod selector")
    endif()
    target_sources(freedink PRIVATE platform/ps5/online/dmod_catalog.cpp
        platform/ps5/online/dmod_http.cpp platform/ps5/online/dmod_archive.cpp)
    target_compile_definitions(freedink PRIVATE FREEDINK_DMOD_ONLINE=1)
endif()


target_include_directories(freedink PRIVATE
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/ps5_stubs
    ${CMAKE_SOURCE_DIR}/src
    ${SDL2_INCLUDE_DIRS}
)

target_link_directories(freedink PRIVATE
    ${SDL2_LIBRARY_DIRS}
)

target_link_libraries(freedink PRIVATE
    ${SDL2_LIBRARIES}
    m
)

if(FREEDINK_NATIVE_PS5)
    target_include_directories(freedink BEFORE PRIVATE ${CMAKE_SOURCE_DIR}/platform/ps5)
    if(FREEDINK_PSG)
        target_sources(freedink PRIVATE platform/ps5/runtime/psg_runtime.cpp
            platform/ps5/runtime/music_bank.cpp platform/ps5/runtime/data_root.cpp
            platform/ps5/runtime/asset_pack.cpp platform/ps5/runtime/console_curl.c)
        set_source_files_properties(platform/ps5/runtime/console_curl.c PROPERTIES
            COMPILE_OPTIONS "-include;${CMAKE_SOURCE_DIR}/platform/ps5/runtime/psg_curl_weak.h")
    else()
        include(platform/ps5/native.cmake)
    endif()
endif()
