#include "thread_heap.hpp"
#include <new>
#include <bit>
#include <unistd.h>
#include <cstdio>
#include <atomic>

namespace spillway {

ThreadHeap::ThreadHeap()
    : avail{}, full{}, nleased{}, id(get_numeric_thread_id()),
      retired_min(SIZE_CLASSES), retired_max(-1)
{
    register_thread_exit_callback(thread_exit_trampoline, this);
}

namespace {

std::size_t heap_mapping_size() {
    static const std::size_t page = static_cast<std::size_t>(sysconf(_SC_PAGESIZE));
    return (sizeof(ThreadHeap) + page - 1) & ~(page - 1);
}

void push_to_queue(PageQueue& q, Page* page) {
    q.count++;
    page->next = nullptr;
    if (q.first == &g_empty_page) {
        page->prev = nullptr;
        q.first = page;
        q.last = page;
    } else {
        page->prev = q.last;
        q.last->next = page;
        q.last = page;
    }
}

void unlink_from_queue(PageQueue& q, Page* page) {
    q.count--;
    if (page->prev != nullptr) page->prev->next = page->next;
    else q.first = (page->next != nullptr) ? page->next : &g_empty_page;

    if (page->next != nullptr) page->next->prev = page->prev;
    else q.last = (page->prev != nullptr) ? page->prev : &g_empty_page;

    page->prev = nullptr;
    page->next = nullptr;
}

struct BlockSizeTable {
    uint32_t block_size[SIZE_CLASSES]{};
    uint16_t slice_count[SIZE_CLASSES]{};

    constexpr BlockSizeTable() {
        for (std::size_t i = LARGE_OBJ_SIZE_MAX / 16; i != 0; --i) {
            std::size_t size = i * 16;
            uint8_t cls = compute_bin_slow(size);
            if (block_size[cls] == 0) {
                block_size[cls]  = static_cast<uint32_t>(size);
                slice_count[cls] = (size <= SMALL_OBJ_SIZE_MAX)  ? SMALL_PAGE_SLICES
                                 : (size <= MEDIUM_OBJ_SIZE_MAX) ? MEDIUM_PAGE_SLICES
                                                                 : LARGE_PAGE_SLICES;
            }
        }
    }
};
constexpr BlockSizeTable g_block_size_table{};   // constant-initialised: usable before main()

constexpr uint32_t RETIRE_MAX_PAGES = 3;
constexpr auto RLX = std::memory_order_relaxed;


void retire_page(Page* d, uint32_t bin) {
    const uint32_t n = d->kind == KIND_SINGLETON ? d->block_size / SLICE_SIZE : g_block_size_table.slice_count[bin];
    const uint32_t slot = uint32_t(d - pool.desc);
    d->lessee.store(0, RLX);
    const uint64_t c = d->ctl.load(RLX);
    d->ctl.store(cw::make(cw::gen(c), 0, cw::FREE, 0, cw::NIL), std::memory_order_release);
    pool.release_run(slot, n);
}


void push_remote(Page* d, uint32_t head_off, void* tail, uint32_t k) {
    uint64_t old = d->ctl.load(std::memory_order_acquire), nw;
    int act;
    do {
        act = 0;
        *static_cast<uint32_t*>(tail) = uint32_t(cw::head(old));
        const uint32_t cnt = cw::count(old) + k;
        nw = (old & ~(cw::HEAD_MASK | cw::CNT_MASK)) | head_off | (uint64_t(cnt) << cw::CNT_SHIFT);
        if (cw::state(old) == cw::DETACHED) {
            const uint32_t live = d->used.load(RLX) - cnt;
            if (live == 0) { nw = cw::with_state(nw, cw::RETIRING); act = 1; }
            else if (!cw::in_pool(old) && live * 2 <= d->capacity) { nw |= cw::POOL_BIT; act = 2; }
        }
    } while (!d->ctl.compare_exchange_weak(old, nw, std::memory_order_acq_rel, std::memory_order_acquire));
    if (act == 1) retire_page(d, cw::bin(nw));
    else if (act == 2) pool.publish_partial(cw::bin(nw), uint32_t(d - pool.desc));
}

void free_remote(Page* d, void* p) {
    push_remote(d, uint32_t(static_cast<char*>(p) - d->base) >> 4, p, 1);
}

void free_singleton(Page* d) { retire_page(d, 0); }

// Move the remote list into the (empty) local list: O(1), no walk.
bool collect(Page* p) {
    uint64_t old = p->ctl.load(RLX);
    while (cw::count(old)) {
        const uint64_t nw = (old & ~(cw::HEAD_MASK | cw::CNT_MASK)) | cw::NIL;
        if (p->ctl.compare_exchange_weak(old, nw, std::memory_order_acquire, RLX)) {
            p->free_head = uint32_t(cw::head(old));
            p->used.store(p->used.load(RLX) - cw::count(old), RLX);
            return true;
        }
    }
    return false;
}

inline bool usable(const Page* p) { return p->free_head != uint32_t(cw::NIL) || p->bump < p->capacity; }

}  // namespace

#ifdef SP_STATS
namespace { std::atomic<uint64_t> st_flush{0}, st_blocks{0}, st_full{0}, st_direct{0};
            __attribute__((destructor)) void st_dump() {
                const uint64_t f = st_flush.load(), b = st_blocks.load();
                std::fprintf(stderr, "[spillway] batch flushes=%llu blocks=%llu avg=%.2f hit-cap=%llu direct=%llu\n",
                             (unsigned long long)f, (unsigned long long)b, f ? double(b) / double(f) : 0.0,
                             (unsigned long long)st_full.load(), (unsigned long long)st_direct.load()); } }
#define ST(x) x.fetch_add(1, std::memory_order_relaxed)
#else
#define ST(x) ((void)0)
#endif

std::size_t ThreadHeap::size_to_class(std::size_t size) {
    if (size > LARGE_OBJ_SIZE_MAX) return SIZE_CLASSES;   // huge: no class
    return g_size_class_table.table[(size + 15) / 16];
}

inline void* ThreadHeap::alloc_class(std::size_t cls) {
    Page* page = avail[cls].first;
    void* block = page->alloc_block();
    if (block == nullptr) [[unlikely]] {
        page = refill(int(cls));
        if (page == nullptr) return nullptr;
        block = page->alloc_block();
    }
    return block;
}

void* ThreadHeap::allocate(std::size_t size) {
    const std::size_t cls = size_to_class(size);
    if (cls == SIZE_CLASSES) [[unlikely]] return allocate_huge(size);
    return alloc_class(cls);
}

void* ThreadHeap::allocate_aligned(std::size_t size, std::size_t align) {
    if (size <= LARGE_OBJ_SIZE_MAX) {
        std::size_t c = size_to_class(size);
        while (c < SIZE_CLASSES && (g_block_size_table.block_size[c] == 0 || g_block_size_table.block_size[c] % align)) ++c;
        if (c < SIZE_CLASSES) return alloc_class(c);
    }
    return allocate_huge(size);   // runs are slot-aligned
}

void* ThreadHeap::allocate_huge(std::size_t size) {
    const uint32_t n = uint32_t((size + SLICE_SIZE - 1) / SLICE_SIZE);
    const int64_t s = pool.acquire_run(n, 1);
    if (s < 0) return nullptr;
    Page* d = pool.desc + s;
    for (uint32_t i = 0; i < n; ++i) pool.desc[s + i].run_head = uint32_t(s);
    d->base = pool.slot_addr(uint32_t(s));
    d->kind = KIND_SINGLETON;
    d->block_size = n * uint32_t(SLICE_SIZE);
    d->capacity = 1; d->bump = 1; d->free_head = uint32_t(cw::NIL);
    d->used.store(1, RLX); d->lessee.store(0, RLX); d->origin.store(0, RLX);
    d->bin = 0; d->in_full = 0; d->retire_expire = 0;
    d->ctl.store(cw::make(cw::gen(d->ctl.load(RLX)) + 1, 0, cw::LEASED, 0, cw::NIL), std::memory_order_release);
    return d->base;
}

void ThreadHeap::deallocate(void* ptr) {
    if (ptr == nullptr) return;
    Page* d = pool.page_of(ptr);
    if (d->lessee.load(RLX) == id) { free_local(d, ptr); return; }
    free_nonlocal(d, ptr);
}

void ThreadHeap::deallocate_without_heap(void* ptr) {
    if (ptr == nullptr) return;
    Page* d = pool.page_of(ptr);
    if (d->kind == KIND_SINGLETON) free_singleton(d);
    else free_remote(d, ptr);
}

void ThreadHeap::free_local(Page* d, void* ptr) {
    d->local_free(ptr);
    if (d->in_full) {                          // has a free block again
        d->in_full = 0;
        unlink_from_queue(full[d->bin], d);
        push_to_queue(avail[d->bin], d);
    }
    if (d->used.load(RLX) == 0) retire(d);
}

void ThreadHeap::free_nonlocal(Page* d, void* ptr) {
    if (d->kind == KIND_SINGLETON) { free_singleton(d); return; }
    if (d->origin.load(RLX) == uint32_t(id) && nleased[d->bin] < RECLAIM_CAP && try_reclaim(d)) {
        free_local(d, ptr);
        return;
    }
    if (d->block_size <= SMALL_OBJ_SIZE_MAX) remote_free(d, ptr);
    else { ST(st_direct); free_remote(d, ptr); }
}


void ThreadHeap::remote_free(Page* d, void* p) {
    const uint32_t off = uint32_t(static_cast<char*>(p) - d->base) >> 4;
    if (rb_page == d) {
        *static_cast<uint32_t*>(p) = rb_head;
        rb_head = off;
        if (++rb_n >= REMOTE_BATCH) flush_remote();
        return;
    }
    flush_remote();
    rb_page = d; rb_head = off; rb_tail = static_cast<char*>(p); rb_n = 1;
}

void ThreadHeap::flush_remote() {
    if (rb_page == nullptr) return;
#ifdef SP_STATS
    ST(st_flush); st_blocks.fetch_add(rb_n, std::memory_order_relaxed); if (rb_n >= REMOTE_BATCH) ST(st_full);
#endif
    Page* d = rb_page; rb_page = nullptr;
    push_remote(d, rb_head, rb_tail, rb_n);
}

bool ThreadHeap::try_reclaim(Page* d) {
    if (!try_lease(d, d->bin, false)) return false;
    d->lessee.store(id, RLX);
    d->in_full = 1;                            // free_local moves it to avail
    push_to_queue(full[d->bin], d);
    nleased[d->bin]++;
    return true;
}


void ThreadHeap::detach(Page* d) {
    const uint32_t bin = d->bin;
    d->lessee.store(0, RLX);
    d->in_full = 0;
    nleased[bin]--;
    uint64_t old = d->ctl.load(std::memory_order_acquire), nw;
    int act;
    do {
        act = 0;
        const uint32_t live = d->used.load(RLX) - cw::count(old);
        nw = cw::with_state(old & ~cw::POOL_BIT, cw::DETACHED);
        if (live == 0) { nw = cw::with_state(nw, cw::RETIRING); act = 1; }
        else if (live * 2 <= d->capacity) { nw |= cw::POOL_BIT; act = 2; }
    } while (!d->ctl.compare_exchange_weak(old, nw, std::memory_order_acq_rel, std::memory_order_acquire));
    if (act == 1) retire_page(d, bin);
    else if (act == 2) pool.publish_partial(bin, uint32_t(d - pool.desc));
}


void ThreadHeap::retire(Page* p) {
    PageQueue& q = avail[p->bin];
    const bool small = g_block_size_table.slice_count[p->bin] <= SMALL_PAGE_SLICES;
    if (q.count <= RETIRE_MAX_PAGES && (q.count == 1 || small)) {
        if (p->retire_expire != 0) return;
        p->retire_expire = small ? RETIRE_CYCLES : RETIRE_CYCLES / 4;
        if (p->bin < retired_min) retired_min = p->bin;
        if (p->bin > retired_max) retired_max = p->bin;
        return;
    }
    free_page(p);
}

void ThreadHeap::free_page(Page* p) {
    const uint32_t bin = p->bin;
    unlink_from_queue(avail[bin], p);
    nleased[bin]--;
    retire_page(p, bin);
}

void ThreadHeap::sweep_retired() {
    if (retired_max < retired_min) return;
    int lo = SIZE_CLASSES, hi = -1;
    for (int cls = retired_min; cls <= retired_max; ++cls) {
        Page* p = avail[cls].first;
        if (p == &g_empty_page) continue;
        for (int n = 0; p != nullptr && n < 3; ++n) {
            Page* next = p->next;
            if (p->retire_expire != 0) {
                if (p->used.load(RLX) != 0)       p->retire_expire = 0;   // it was reused
                else if (--p->retire_expire == 0) free_page(p);
                else { if (cls < lo) lo = cls; if (cls > hi) hi = cls; }
            }
            p = next;
        }
    }
    retired_min = lo;
    retired_max = hi;
}

void ThreadHeap::make_full(Page* p) {
    if (full[p->bin].count < RETAIN_FULL) { p->in_full = 1; push_to_queue(full[p->bin], p); }
    else detach(p);
}


Page* ThreadHeap::take_usable_head(int cls) {
    PageQueue& q = avail[cls];
    for (;;) {
        Page* p = q.first;
        if (p == &g_empty_page) return nullptr;
        if (usable(p) || collect(p)) { p->retire_expire = 0; return p; }
        unlink_from_queue(q, p);
        make_full(p);
    }
}


bool ThreadHeap::scan_full(int cls) {
    bool found = false;
    PageQueue& q = full[cls];
    for (Page* p = q.first; p != &g_empty_page && p != nullptr;) {
        Page* next = p->next;
        if (cw::count(p->ctl.load(RLX)) && collect(p)) {
            unlink_from_queue(q, p);
            p->in_full = 0;
            push_to_queue(avail[cls], p);
            found = true;
        }
        p = next;
    }
    return found;
}

Page* ThreadHeap::fresh_page(int cls) {
    const uint32_t n = g_block_size_table.slice_count[cls], bs = g_block_size_table.block_size[cls];
    const int64_t s = pool.acquire_run(n, n);
    if (s < 0) return nullptr;
    Page* d = pool.desc + s;
    for (uint32_t i = 0; i < n; ++i) pool.desc[s + i].run_head = uint32_t(s);
    d->base = pool.slot_addr(uint32_t(s));
    d->kind = KIND_NORMAL; d->bin = uint8_t(cls); d->in_full = 0; d->retire_expire = 0;
    d->block_size = bs; d->capacity = (n * uint32_t(SLICE_SIZE)) / bs;
    d->bump = 0; d->free_head = uint32_t(cw::NIL);
    d->used.store(0, RLX); d->origin.store(uint32_t(id), RLX); d->lessee.store(id, RLX);
    d->ctl.store(cw::make(cw::gen(d->ctl.load(RLX)) + 1, uint64_t(cls), cw::LEASED, 0, cw::NIL), std::memory_order_release);
    nleased[cls]++;
    push_to_queue(avail[cls], d);
    return d;
}

Page* ThreadHeap::refill(int cls) {
    flush_remote();
    if (Page* p = take_usable_head(cls)) return p;
    if (scan_full(cls)) if (Page* p = take_usable_head(cls)) return p;
    sweep_retired();

    if (Page* p = pool.claim_partial(uint32_t(cls))) {
        p->lessee.store(id, RLX);
        p->origin.store(uint32_t(id), RLX);
        p->in_full = 0; p->retire_expire = 0; p->next = p->prev = nullptr;
        nleased[cls]++;
        if (usable(p) || collect(p)) { push_to_queue(avail[cls], p); return p; }
        p->in_full = 1;
        push_to_queue(full[cls], p);
    }
    return fresh_page(cls);
}


ThreadHeap* ThreadHeap::create() {
    const std::size_t size = heap_mapping_size();
    void* mem = reserve(size);
    if (mem == nullptr) return nullptr;
    if (!commit(mem, size)) { release(mem, size); return nullptr; }
    return new (mem) ThreadHeap();
}

void ThreadHeap::thread_exit_trampoline(void* arg) {
    ThreadHeap* heap = static_cast<ThreadHeap*>(arg);
    thread_heap_ptr = nullptr;      // a later TLS destructor must not see the dying heap
    thread_heap_gone = true;        // ... and must not create a new one
    heap->on_thread_exit();
    heap->~ThreadHeap();
    release(heap, heap_mapping_size());
}


void ThreadHeap::on_thread_exit() {
    flush_remote();
    for (int cls = 0; cls < SIZE_CLASSES; ++cls) {
        for (PageQueue* q : {&avail[cls], &full[cls]}) {
            while (q->first != &g_empty_page) {
                Page* p = q->first;
                unlink_from_queue(*q, p);
                detach(p);
            }
        }
    }
}

bool ThreadHeap::debug_check() const {
    auto fail = [](const char* what, int cls) { std::fprintf(stderr, "debug_check: %s (class %d)\n", what, cls); return false; };
    for (int cls = 0; cls < SIZE_CLASSES; ++cls) {
        uint32_t leased = 0;
        for (int k = 0; k < 2; ++k) {
            const PageQueue& q = k ? full[cls] : avail[cls];
            uint32_t n = 0;
            for (Page* p = q.first == &g_empty_page ? nullptr : q.first; p != nullptr; p = p->next) {
                if (++n > q.count) return fail("queue longer than count", cls);
                if (p->lessee.load(RLX) != id) return fail("queued page not leased by us", cls);
                if (p->bin != cls) return fail("wrong bin", cls);
                if (bool(p->in_full) != bool(k)) return fail("in_full mismatch", cls);
                if (p->used.load(RLX) > p->capacity) return fail("used > capacity", cls);
                if (cw::state(p->ctl.load(RLX)) != cw::LEASED) return fail("queued page not LEASED", cls);
                if (p->next == nullptr && q.last != p) return fail("bad tail", cls);
            }
            if (n != q.count) return fail("count mismatch", cls);
            leased += n;
        }
        if (leased != nleased[cls]) return fail("nleased mismatch", cls);
    }
    return true;
}

}
