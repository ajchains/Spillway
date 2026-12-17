#pragma once
#include <cstddef>
#include <cstdint>
#include "global_pool.hpp"
#include "page.hpp"

namespace spillway {

//   small  <= 8 KiB    1-slot pages     medium <= 64 KiB  8-slot pages (aligned)
//   large  <= 512 KiB  64-slot pages    huge   <= 128 MiB singleton run of slots
//   giant  >  128 MiB  dedicated mapping (giant.cpp)
constexpr size_t SMALL_OBJ_SIZE_MAX  = SLICE_SIZE / 8;
constexpr size_t MEDIUM_OBJ_SIZE_MAX = 64 * 1024;
constexpr size_t LARGE_OBJ_SIZE_MAX  = 512 * 1024;
constexpr size_t HUGE_OBJ_SIZE_MAX   = 128 * 1024 * 1024;
constexpr size_t MAX_NATIVE_ALIGN    = SLICE_SIZE;

constexpr uint32_t RETAIN_FULL = 2;     
constexpr uint32_t RECLAIM_CAP = 32;    
constexpr uint32_t HEAPLESS_FREES_BEFORE_HEAP = 64;   
constexpr uint32_t REMOTE_BATCH = 32;   


constexpr uint8_t compute_bin_slow(std::size_t size) {
    std::size_t wsize = (size + sizeof(void*) - 1) / sizeof(void*);
    if (wsize <= 1) return 1;
    if (wsize <= 8) return static_cast<uint8_t>((wsize + 1) & ~1);
    std::size_t w = wsize - 1;
    std::size_t b = 63 - __builtin_clzll(w);
    return static_cast<uint8_t>(((b << 2) + ((w >> (b - 2)) & 0x3)) - 3);
}
static_assert(compute_bin_slow(LARGE_OBJ_SIZE_MAX) == SIZE_CLASSES - 1);

struct SizeClassTable {
    uint8_t table[LARGE_OBJ_SIZE_MAX / 16 + 1]{};
    constexpr SizeClassTable() {
        for (std::size_t i = 0; i <= LARGE_OBJ_SIZE_MAX / 16; ++i) table[i] = compute_bin_slow(i * 16);
        table[0] = table[1];
    }
};
inline constexpr SizeClassTable g_size_class_table{};

struct PageQueue {
    Page* first = &g_empty_page;
    Page* last  = &g_empty_page;
    uint32_t count = 0;
};

struct ThreadHeap;

extern constinit thread_local ThreadHeap* thread_heap_ptr;
extern constinit thread_local bool thread_heap_gone;


struct ThreadHeap {
    PageQueue avail[SIZE_CLASSES];     
    PageQueue full[SIZE_CLASSES];      
    uint32_t  nleased[SIZE_CLASSES];
    uint64_t  id;
    int retired_min, retired_max;
    Page*    rb_page = nullptr;   
    uint32_t rb_head = 0, rb_n = 0;
    char*    rb_tail = nullptr;

    ThreadHeap();
    ThreadHeap(const ThreadHeap&) = delete;
    ThreadHeap& operator=(const ThreadHeap&) = delete;

    static ThreadHeap* create();
    static void deallocate_without_heap(void* ptr);

    void* allocate(std::size_t size);
    void* allocate_aligned(std::size_t size, std::size_t align);   // align <= MAX_NATIVE_ALIGN
    void  deallocate(void* ptr);
    bool  debug_check() const;

private:
    static void thread_exit_trampoline(void* arg);
    void on_thread_exit();
    static std::size_t size_to_class(std::size_t size);

    void* alloc_class(std::size_t cls);
    void* allocate_huge(std::size_t size);
    Page* refill(int cls);
    Page* take_usable_head(int cls);
    bool  scan_full(int cls);
    Page* fresh_page(int cls);
    void  make_full(Page* p);
    void  free_local(Page* d, void* ptr);
    void  free_nonlocal(Page* d, void* ptr);
    void  remote_free(Page* d, void* ptr);
    void  flush_remote();
    bool  try_reclaim(Page* d);
    void  detach(Page* d);
    void  retire(Page* page);
    void  free_page(Page* page);
    void  sweep_retired();
};

}
