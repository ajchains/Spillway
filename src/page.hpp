#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace spillway {

constexpr size_t   SLICE_SIZE = 64 * 1024;          
constexpr uint32_t SMALL_PAGE_SLICES  = 1;
constexpr uint32_t MEDIUM_PAGE_SLICES = 8;
constexpr uint32_t LARGE_PAGE_SLICES  = 64;
constexpr uint32_t RETIRE_CYCLES = 16;
constexpr int      SIZE_CLASSES = 61;


namespace cw {
constexpr uint64_t NIL = 0x7FFFF;
constexpr int CNT_SHIFT = 19, ST_SHIFT = 32, POOL_SHIFT = 34, BIN_SHIFT = 35, GEN_SHIFT = 42;
constexpr uint64_t HEAD_MASK = NIL;
constexpr uint64_t CNT_MASK  = uint64_t{0x1FFF} << CNT_SHIFT;
constexpr uint64_t ST_MASK   = uint64_t{3} << ST_SHIFT;
constexpr uint64_t POOL_BIT  = uint64_t{1} << POOL_SHIFT;
enum : uint64_t { FREE = 0, LEASED = 1, DETACHED = 2, RETIRING = 3 };

constexpr uint64_t head(uint64_t c)   { return c & HEAD_MASK; }
constexpr uint32_t count(uint64_t c)  { return uint32_t(c >> CNT_SHIFT) & 0x1FFF; }
constexpr uint64_t state(uint64_t c)  { return (c >> ST_SHIFT) & 3; }
constexpr bool     in_pool(uint64_t c){ return (c & POOL_BIT) != 0; }
constexpr uint32_t bin(uint64_t c)    { return uint32_t(c >> BIN_SHIFT) & 0x7F; }
constexpr uint64_t gen(uint64_t c)    { return c >> GEN_SHIFT; }
constexpr uint64_t with_state(uint64_t c, uint64_t s) { return (c & ~ST_MASK) | (s << ST_SHIFT); }
constexpr uint64_t make(uint64_t g, uint64_t b, uint64_t s, uint64_t cnt, uint64_t h) {
    return h | (cnt << CNT_SHIFT) | (s << ST_SHIFT) | (b << BIN_SHIFT) | ((g & 0x3FFFFF) << GEN_SHIFT);
}
}

enum : uint8_t { KIND_NORMAL = 0, KIND_SINGLETON = 1 };


struct alignas(128) Page {
    alignas(64) std::atomic<uint64_t> ctl{0};

    alignas(64) std::atomic<uint64_t> lessee{0};   
    char*    base = nullptr;
    uint32_t run_head = 0;                         
    uint32_t capacity = 0;
    uint32_t block_size = 0;
    std::atomic<uint32_t> origin{0};               
    uint8_t  kind = KIND_NORMAL;
    uint8_t  bin = 0;

    alignas(64) Page* next = nullptr;
    Page*    prev = nullptr;
    uint32_t free_head = uint32_t(cw::NIL);        
    uint32_t bump = 0;                             
    std::atomic<uint32_t> used{0};                 
    uint8_t  in_full = 0;
    uint8_t  retire_expire = 0;

    void* alloc_block() {
        if (free_head != uint32_t(cw::NIL)) {
            char* b = base + (size_t(free_head) << 4);
            free_head = *reinterpret_cast<uint32_t*>(b);
            used.store(used.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
            return b;
        }
        if (bump < capacity) {
            char* b = base + size_t(bump++) * block_size;
            used.store(used.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
            return b;
        }
        return nullptr;
    }

    void local_free(void* p) {
        *reinterpret_cast<uint32_t*>(p) = free_head;
        free_head = uint32_t(static_cast<char*>(p) - base) >> 4;
        used.store(used.load(std::memory_order_relaxed) - 1, std::memory_order_relaxed);
    }
};
static_assert(sizeof(Page) == 256);

extern Page g_empty_page;

}
