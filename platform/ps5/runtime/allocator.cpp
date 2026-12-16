#include "../data_root.h"
// syobon-action-ps5 - what the title runtime lacks for PacBrew's libraries.
// Copyright (C) 2026 Andrei Kvapil
// SPDX-License-Identifier: GPL-3.0-or-later

// Symbols PacBrew's libraries and libc++ import that the title's runtime does
// not provide.
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cctype>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <langinfo.h>

// The title's libc heap stops at about 16 MiB, and SDL wants an 8 MiB
// 1920x1080 window surface plus the game's own. Large blocks are mapped
// directly instead; the registry tells them apart from the heap's.
#include <atomic>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/mman.h>
#include "pool.hpp"

extern "C"
{
    void *__real_malloc(size_t);
    void __real_free(void *);
    void *__real_calloc(size_t, size_t);
    void *__real_realloc(void *, size_t);
    int __real_posix_memalign(void **, size_t, size_t);
    size_t __real_malloc_usable_size(void *);
}

namespace
{
constexpr size_t kMappedThreshold = 256 << 10;
constexpr size_t kMappedMax = 1024;

struct Mapped
{
    void *base;
    size_t size;
};

Mapped mapped[kMappedMax];
size_t mappedCount;
std::atomic_flag mappedLock = ATOMIC_FLAG_INIT;

static size_t mappedBytes, peakBytes;
static std::atomic<unsigned long> heapFailures{0}, dupFailures{0}, events{0};
static std::atomic<size_t> publishedBytes{0}, publishedPeak{0}, publishedCount{0};
static std::atomic<unsigned long> lastReport{0};
static std::atomic<bool> poolPreferred{false};
static std::atomic<unsigned long> poolHits{0};
static void event(const char *kind, size_t size, const void *ptr, const char *context="") {
    unsigned long seq=++events;
    bool urgent=!strcmp(kind,"strdup_fail") || !strcmp(kind,"mmap_fail");
    if(!urgent && seq!=1 && seq%256!=0) return;
    int prior=errno;
    struct timespec ts{};
    if(!urgent && seq!=1){
        if(clock_gettime(CLOCK_MONOTONIC,&ts)==0){
            unsigned long now=ts.tv_sec;
            unsigned long last=lastReport.load();
            if(now<last+5 || !lastReport.compare_exchange_strong(last,now)){errno=prior;return;}
        }
    }
    errno=prior;
    int saved=errno;
    char line[512];
    size_t pool_regions=0,pool_used=0,pool_live=0; {fallback_pool::Guard g;pool_regions=fallback_pool::count;pool_used=fallback_pool::used;pool_live=fallback_pool::live;}
    int n=snprintf(line,sizeof(line),"event=%lu %s size=%zu ptr=%p mapped=%zu peak=%zu blocks=%zu heap_fail=%lu strdup_fail=%lu pool_regions=%zu pool_used=%zu pool_live=%zu pool_hits=%lu context=%.120s\n",seq,kind,size,ptr,publishedBytes.load(),publishedPeak.load(),publishedCount.load(),heapFailures.load(),dupFailures.load(),pool_regions,pool_used,pool_live,poolHits.load(),context?context:"(null)");
    int fd=open(FD_DATA_PATH("/memory-performance.log"),O_WRONLY|O_CREAT|O_APPEND,0666);
    if(fd>=0){if(n>0) (void)write(fd,line,n<(int)sizeof(line)?n:sizeof(line)-1);close(fd);}
    errno=saved;
}
static void publish(){publishedBytes.store(mappedBytes);publishedPeak.store(peakBytes);publishedCount.store(mappedCount);}
struct Guard
{
    Guard()
    {
        while (mappedLock.test_and_set(std::memory_order_acquire))
        {
        }
    }
    ~Guard()
    {
        mappedLock.clear(std::memory_order_release);
    }
};

void *mapBlock(size_t size)
{
    if(size>SIZE_MAX-0x3fff){errno=ENOMEM;return nullptr;}
    size = (size + 0x3fff) & ~size_t(0x3fff);
    void *base = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (base == MAP_FAILED) { event("mmap_fail",size,nullptr); return nullptr; }
    Guard guard;
    if (mappedCount == kMappedMax)
    {
        munmap(base, size);
        return nullptr;
    }
    mapped[mappedCount++] = {base, size};
    mappedBytes+=size; if(mappedBytes>peakBytes)peakBytes=mappedBytes; publish();
    if(size>=262144 || mappedCount%64==0) event("map",size,base);
    return base;
}

// The mapped size of block, or 0 when the heap owns it; release drops it
size_t findBlock(void *block, bool release)
{
    Guard guard;
    for (size_t i = 0; i < mappedCount; i++)
    {
        if (mapped[i].base != block)
            continue;
        size_t size = mapped[i].size;
        if (release) { mapped[i] = mapped[--mappedCount]; mappedBytes-=size; publish(); if(size>=262144)event("unmap",size,block); }
        return size;
    }
    return 0;
}
} // namespace

extern "C"
{
    void *__wrap_malloc(size_t size)
    {
        if (size >= kMappedThreshold)
            return mapBlock(size);
        if(poolPreferred.load(std::memory_order_relaxed)){if(void *p=fallback_pool::allocate(size)){++poolHits;return p;}}
        void *p = __real_malloc(size);
        if(!p){++heapFailures;poolPreferred.store(true,std::memory_order_relaxed);event("malloc_fail",size,p);} return p ? p : fallback_pool::allocate(size);
    }

    void __wrap_free(void *block)
    {
        if (!block)
            return;
        if(fallback_pool::release(block))return;
        if (size_t size = findBlock(block, true))
            munmap(block, size);
        else
            __real_free(block);
    }

    void *__wrap_calloc(size_t count, size_t size)
    {
        if (size && count > SIZE_MAX / size)
            return nullptr;
        if (count * size >= kMappedThreshold)
            return mapBlock(count * size); // anonymous mappings are zeroed
        if(poolPreferred.load(std::memory_order_relaxed)){if(void *p=fallback_pool::allocate(count*size)){++poolHits;memset(p,0,count*size);return p;}}
        void *p = __real_calloc(count, size);
        if(!p){++heapFailures;poolPreferred.store(true,std::memory_order_relaxed);event("calloc_fail",count*size,p);} if(p)return p; p=fallback_pool::allocate(count*size); if(p)memset(p,0,count*size); return p;
    }

    void *__wrap_realloc(void *block, size_t size)
    {
        if (!block)
            return __wrap_malloc(size);
        if(!size){__wrap_free(block);return nullptr;}
        bool owned=false; size_t old=fallback_pool::size_of(block,owned); if(owned&&!old){errno=EINVAL;return nullptr;} if(!owned)old=findBlock(block,false);
        if (!old && size < kMappedThreshold) {
            if (!size) { __real_free(block); return nullptr; }
            void *p = __real_realloc(block, size);
            if (p) return p;
            ++heapFailures;poolPreferred.store(true,std::memory_order_relaxed);event("realloc_fail",size,block);
        }
        if (old && size <= old)
            return block;
        if (!old)
            old = __real_malloc_usable_size(block);
        void *moved = __wrap_malloc(size);
        if (!moved)
            return nullptr;
        memcpy(moved, block, old < size ? old : size);
        __wrap_free(block);
        return moved;
    }

    int __wrap_posix_memalign(void **result, size_t alignment, size_t size)
    {
        if(alignment<sizeof(void*) || (alignment&(alignment-1)))return EINVAL;
        if (size >= kMappedThreshold && alignment <= 0x4000)
        {
            *result = mapBlock(size);
            return *result ? 0 : ENOMEM;
        }
        return __real_posix_memalign(result, alignment, size);
    }
}

extern "C" char *__real_strdup(const char *);
extern "C" char *__wrap_strdup(const char *s){if(!s)return nullptr; size_t n=strlen(s)+1; char *p=static_cast<char*>(__wrap_malloc(n)); if(!p){++dupFailures;event("strdup_fail",n,p,s);return nullptr;} memcpy(p,s,n);return p;}
extern "C" void ps5_memory_checkpoint(const char *s){event("sprite",0,nullptr,s);}

extern "C" size_t __wrap_malloc_usable_size(void *p){if(!p)return 0;bool owned=false;size_t n=fallback_pool::size_of(p,owned);if(owned)return n;n=findBlock(p,false);return n?n:__real_malloc_usable_size(p);}
