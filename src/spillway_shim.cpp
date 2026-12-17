
#include "spillway.hpp"
#include "thread_heap.hpp"
#include "global_pool.hpp"
#include "page.hpp"
#include "giant.hpp"
#include <sys/mman.h>
#include <unistd.h>
#include <cerrno>
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace spillway { extern GlobalPool pool; }
using namespace spillway;

#define EXPORT extern "C" __attribute__((visibility("default")))

namespace {

constexpr uint64_t kMagic = 0x53504C4C57415931ull;
struct LargeHdr { void* base; size_t map_size; size_t user_size; uint64_t magic; };
static_assert(sizeof(LargeHdr) == 32, "header must keep 16-byte alignment");

inline size_t round_up(size_t x, size_t a) { return (x + a - 1) & ~(a - 1); }
inline bool is_pow2(size_t x) { return x != 0 && (x & (x - 1)) == 0; }

void* large_alloc(size_t size, size_t align) {
    if (align < 16) align = 16;
    if (size > SIZE_MAX / 4) { errno = ENOMEM; return nullptr; }
    const size_t map_size = round_up(size + align + sizeof(LargeHdr), 4096);
    void* base = mmap(nullptr, map_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (base == MAP_FAILED) { errno = ENOMEM; return nullptr; }
    const uintptr_t user = round_up(reinterpret_cast<uintptr_t>(base) + sizeof(LargeHdr), align);
    auto* h = reinterpret_cast<LargeHdr*>(user - sizeof(LargeHdr));
    *h = LargeHdr{base, map_size, size, kMagic};
    return reinterpret_cast<void*>(user);
}

inline LargeHdr* large_hdr(void* p) {
    auto* h = reinterpret_cast<LargeHdr*>(reinterpret_cast<uintptr_t>(p) - sizeof(LargeHdr));
    return h->magic == kMagic ? h : nullptr;
}

size_t usable(void* p) {
    if (pool.owns(p)) return pool.page_of(p)->block_size;
    if (giant_owns(p)) return giant_usable(p);
    if (LargeHdr* h = large_hdr(p))
        return static_cast<size_t>(static_cast<char*>(h->base) + h->map_size - static_cast<char*>(p));
    return 0;
}

void* aligned(size_t align, size_t size) {
    if (align <= MAX_NATIVE_ALIGN) {
        void* p = align <= 16 ? allocate(size) : allocate_aligned(size, align);
        if (!p) errno = ENOMEM;
        return p;
    }
    return large_alloc(size, align);
}

} 

namespace {
constexpr auto RLX = std::memory_order_relaxed;

__attribute__((noinline)) void* malloc_slow(size_t size) {
    void* p = allocate(size);         
    if (!p) errno = ENOMEM;
    return p;
}

__attribute__((noinline)) void free_slow(void* p) {
    if (p == nullptr) return;
    if (pool.owns(p) || giant_owns(p)) { deallocate(p); return; }
    if (LargeHdr* h = large_hdr(p)) munmap(h->base, h->map_size);
}
}  // namespace

EXPORT void* malloc(size_t size) noexcept {
    ThreadHeap* h = thread_heap_ptr;
    if (h != nullptr && size <= LARGE_OBJ_SIZE_MAX) [[likely]] {
        Page* p = h->avail[g_size_class_table.table[(size + 15) >> 4]].first;
        char* b;
        const uint32_t fh = p->free_head;
        if (fh != uint32_t(cw::NIL)) [[likely]] {
            b = p->base + (size_t(fh) << 4);
            p->free_head = *reinterpret_cast<uint32_t*>(b);
        } else {
            const uint32_t bp = p->bump;                 
            if (bp >= p->capacity) return malloc_slow(size);
            p->bump = bp + 1;
            b = p->base + size_t(bp) * p->block_size;
        }
        p->used.store(p->used.load(RLX) + 1, RLX);
        return b;
    }
    return malloc_slow(size);
}

EXPORT void free(void* p) noexcept {
    const uintptr_t off = reinterpret_cast<uintptr_t>(p) - pool.base_.load(RLX);
    if (off < pool.size_.load(RLX)) [[likely]] {         
        ThreadHeap* h = thread_heap_ptr;
        if (h != nullptr) [[likely]] {
            const uint32_t s = uint32_t(off / SLICE_SIZE);
            Page* d = pool.desc + s;
            const uint32_t rh = d->run_head;
            if (rh != s) d = pool.desc + rh;
            if (d->lessee.load(RLX) == h->id) [[likely]] {
                const uint32_t u = d->used.load(RLX);
                if (u > 1 && !d->in_full) [[likely]] {   // not the last block, page already in avail
                    *static_cast<uint32_t*>(p) = d->free_head;
                    d->free_head = uint32_t(static_cast<char*>(p) - d->base) >> 4;
                    d->used.store(u - 1, RLX);
                    return;
                }
            }
        }
    }
    free_slow(p);
}

EXPORT void* calloc(size_t n, size_t m) noexcept {
    size_t total;
    if (__builtin_mul_overflow(n, m, &total)) { errno = ENOMEM; return nullptr; }
    void* p = malloc(total);
    // Recycled slices are dirty; only a fresh giant mapping is known to be zero.
    if (p && total <= HUGE_OBJ_SIZE_MAX) memset(p, 0, total);
    return p;
}

EXPORT void* realloc(void* p, size_t size) noexcept {
    if (p == nullptr) return malloc(size);
    if (size == 0) { free(p); return nullptr; }
    const size_t old = usable(p);
    if (size <= old) return p;
    void* q = malloc(size);
    if (!q) return nullptr;
    memcpy(q, p, old);
    free(p);
    return q;
}

EXPORT void* reallocarray(void* p, size_t n, size_t m) noexcept {
    size_t total;
    if (__builtin_mul_overflow(n, m, &total)) { errno = ENOMEM; return nullptr; }
    return realloc(p, total);
}

EXPORT void* memalign(size_t align, size_t size) noexcept {
    if (!is_pow2(align)) { errno = EINVAL; return nullptr; }
    return aligned(align, size);
}

EXPORT int posix_memalign(void** out, size_t align, size_t size) noexcept {
    if (!is_pow2(align) || align % sizeof(void*) != 0) return EINVAL;
    void* p = aligned(align, size);
    if (!p) return ENOMEM;
    *out = p;
    return 0;
}

EXPORT void* aligned_alloc(size_t align, size_t size) noexcept { return memalign(align, size); }
EXPORT void* valloc(size_t size) noexcept { return aligned(static_cast<size_t>(sysconf(_SC_PAGESIZE)), size); }
EXPORT void* pvalloc(size_t size) noexcept {
    const size_t pg = static_cast<size_t>(sysconf(_SC_PAGESIZE));
    return aligned(pg, round_up(size ? size : 1, pg));
}
EXPORT size_t malloc_usable_size(void* p) noexcept { return p ? usable(p) : 0; }
