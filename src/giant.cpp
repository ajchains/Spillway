#include "giant.hpp"
#include "page.hpp"
#include "platform_backend.hpp"
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <new>
#include <unistd.h>

namespace spillway {

namespace {


constexpr std::size_t REG_SLOTS = 4096;
constexpr uintptr_t   REG_TOMB  = 2;
std::atomic<uintptr_t> g_registry[REG_SLOTS];   

inline uintptr_t key_of(const void* base) { return reinterpret_cast<uintptr_t>(base) | 1; }
inline std::size_t slot_of(uintptr_t key) {
    return static_cast<std::size_t>(((key >> 25) * 0x9E3779B97F4A7C15ull) >> 52);   
}

bool reg_insert(uintptr_t key) {
    const std::size_t h = slot_of(key);
    for (std::size_t n = 0; n < REG_SLOTS; ++n) {
        auto& s = g_registry[(h + n) & (REG_SLOTS - 1)];
        uintptr_t v = s.load(std::memory_order_relaxed);
        if ((v == 0 || v == REG_TOMB) &&
            s.compare_exchange_strong(v, key, std::memory_order_release, std::memory_order_relaxed))
            return true;
    }
    return false;
}

bool reg_erase(uintptr_t key) {
    const std::size_t h = slot_of(key);
    for (std::size_t n = 0; n < REG_SLOTS; ++n) {
        auto& s = g_registry[(h + n) & (REG_SLOTS - 1)];
        uintptr_t v = s.load(std::memory_order_acquire);
        if (v == key) { s.store(REG_TOMB, std::memory_order_release); return true; }
        if (v == 0) return false;
    }
    return false;
}

bool reg_contains(uintptr_t key) {
    const std::size_t h = slot_of(key);
    for (std::size_t n = 0; n < REG_SLOTS; ++n) {
        uintptr_t v = g_registry[(h + n) & (REG_SLOTS - 1)].load(std::memory_order_acquire);
        if (v == key) return true;
        if (v == 0) return false;
    }
    return false;
}

struct GiantHdr { std::size_t map_size; std::size_t user_size; };

inline char* base_of(const void* p) {
    return reinterpret_cast<char*>(reinterpret_cast<uintptr_t>(p) & ~(GIANT_ALIGN - 1));
}

} 

void* giant_alloc(std::size_t size) {
    if (size > SIZE_MAX / 4) { errno = ENOMEM; return nullptr; }
    static const std::size_t pg = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
    const std::size_t map_size = (SLICE_SIZE + size + pg - 1) & ~(pg - 1);

    void* raw = reserve(map_size + GIANT_ALIGN);
    if (raw == nullptr) return nullptr;
    const uintptr_t r       = reinterpret_cast<uintptr_t>(raw);
    const uintptr_t aligned = (r + GIANT_ALIGN - 1) & ~(GIANT_ALIGN - 1);
    const uintptr_t end     = r + map_size + GIANT_ALIGN;
    if (aligned > r) release(raw, aligned - r);
    release(reinterpret_cast<void*>(aligned + map_size), end - (aligned + map_size));  

    void* base = reinterpret_cast<void*>(aligned);
    if (!commit(base, map_size)) { release(base, map_size); return nullptr; }

    new (base) GiantHdr{map_size, size};
    if (!reg_insert(key_of(base))) { release(base, map_size); errno = ENOMEM; return nullptr; }
    return static_cast<char*>(base) + SLICE_SIZE;
}

void giant_free(void* p) {
    char* base = base_of(p);
    const std::size_t sz = reinterpret_cast<GiantHdr*>(base)->map_size;
    reg_erase(key_of(base));         
    release(base, sz);
}

bool giant_owns(const void* p) {
    return reg_contains(key_of(base_of(p)));
}

std::size_t giant_usable(const void* p) {
    return reinterpret_cast<GiantHdr*>(base_of(p))->map_size - SLICE_SIZE;
}

}
