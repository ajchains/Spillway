#include "spillway.hpp"
#include "thread_heap.hpp"
#include "global_pool.hpp"
#include "giant.hpp"

namespace spillway {

constinit GlobalPool pool;
constinit thread_local ThreadHeap* thread_heap_ptr = nullptr;
constinit thread_local bool thread_heap_gone = false;      // set when this thread's heap was torn down
static thread_local uint32_t heapless_frees = 0;

static inline ThreadHeap* heap() {
    if (thread_heap_ptr == nullptr) thread_heap_ptr = ThreadHeap::create();
    return thread_heap_ptr;
}

void* allocate(std::size_t size) {
    if (size > HUGE_OBJ_SIZE_MAX) return giant_alloc(size);
    ThreadHeap* h = heap();
    return h ? h->allocate(size) : nullptr;
}

// align must be a power of two <= MAX_NATIVE_ALIGN
void* allocate_aligned(std::size_t size, std::size_t align) {
    if (size > HUGE_OBJ_SIZE_MAX) return giant_alloc(size);   // 32 MiB aligned
    ThreadHeap* h = heap();
    return h ? h->allocate_aligned(size, align) : nullptr;
}

void deallocate(void* ptr) {
    if (ptr == nullptr) return;
    if (!pool.owns(ptr)) [[unlikely]] { giant_free(ptr); return; }
    if (thread_heap_ptr == nullptr) [[unlikely]] {
        if (!thread_heap_gone && ++heapless_frees == HEAPLESS_FREES_BEFORE_HEAP) thread_heap_ptr = ThreadHeap::create();
        if (thread_heap_ptr == nullptr) { ThreadHeap::deallocate_without_heap(ptr); return; }
    }
    thread_heap_ptr->deallocate(ptr);
}

}
