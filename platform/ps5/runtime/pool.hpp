#pragma once
#include <cstddef>
#include <cstdint>
#include <sys/mman.h>
#include <atomic>
#include <new>
namespace fallback_pool {
constexpr size_t region_size=64ul<<20, max_regions=8, alignment=16;
struct alignas(16) Block { size_t size; Block *prev,*next; bool available; };
static_assert(sizeof(Block)%alignment==0,"alignment");
struct Region { void *base; Block *first; };
static Region regions[max_regions]{};
static size_t count=0, live=0, used=0;
static std::atomic_flag lock=ATOMIC_FLAG_INIT;
struct Guard { Guard(){while(lock.test_and_set(std::memory_order_acquire)){} } ~Guard(){lock.clear(std::memory_order_release);} };
static Block *locate(void *p, bool &owned){ uintptr_t a=(uintptr_t)p; owned=false; for(size_t i=0;i<count;i++){uintptr_t b=(uintptr_t)regions[i].base;if(a>b && a-b<region_size){owned=true; for(Block *x=regions[i].first;x;x=x->next) if(x+1==p && !x->available)return x; return nullptr;}}return nullptr; }
static void *allocate(size_t n){ if(n>region_size-sizeof(Block)-alignment)return nullptr; n=(n?n:1);n=(n+alignment-1)&~(alignment-1); Guard g; for(;;){for(size_t i=0;i<count;i++)for(Block *b=regions[i].first;b;b=b->next){if(!b->available||b->size<n)continue;if(b->size-n>=sizeof(Block)+alignment){Block *x=(Block*)((char*)(b+1)+n);new (x) Block{b->size-n-sizeof(Block),b,b->next,true};if(x->next)x->next->prev=x;b->next=x;b->size=n;}b->available=false;++live;used+=b->size;return b+1;}if(count==max_regions)return nullptr;void *p=mmap(nullptr,region_size,PROT_READ|PROT_WRITE,MAP_PRIVATE|MAP_ANON,-1,0);if(p==MAP_FAILED)return nullptr;Block *b=(Block*)p;new (b) Block{region_size-sizeof(Block),nullptr,nullptr,true};regions[count++]={p,b};}}
static bool release(void *p){Guard g;bool owned;Block *b=locate(p,owned);if(!b)return owned;--live;used-=b->size;b->available=true;if(b->next&&b->next->available){Block *x=b->next;b->size+=sizeof(Block)+x->size;b->next=x->next;if(b->next)b->next->prev=b;}if(b->prev&&b->prev->available){Block *x=b->prev;x->size+=sizeof(Block)+b->size;x->next=b->next;if(x->next)x->next->prev=x;}return true;}
static size_t size_of(void *p,bool &owned){Guard g;Block *b=locate(p,owned);return b?b->size:0;}
}
