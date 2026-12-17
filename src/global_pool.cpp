#include "global_pool.hpp"
#include <bit>
#include <new>

namespace spillway {

bool try_lease(Page* d, uint32_t bin, bool pooled) {
    uint64_t old = d->ctl.load(std::memory_order_acquire);
    while (cw::state(old) == cw::DETACHED && cw::bin(old) == bin && (!pooled || cw::in_pool(old))) {
        const uint64_t nw = cw::with_state(old & ~cw::POOL_BIT, cw::LEASED);
        if (d->ctl.compare_exchange_weak(old, nw, std::memory_order_acq_rel, std::memory_order_acquire)) return true;
    }
    return false;
}

bool GlobalPool::init() {
    std::lock_guard<std::mutex> g(mu);
    if (base_.load(std::memory_order_acquire)) return true;

    uint32_t n = MAX_ARENAS;
    void* raw = nullptr;
    for (; n >= 1; n /= 2) {
        raw = reserve(size_t(n) * ARENA_SIZE + ARENA_SIZE);
        if (raw) break;
    }
    if (!raw) return false;
    const uintptr_t r = uintptr_t(raw), aligned = (r + ARENA_SIZE - 1) & ~(ARENA_SIZE - 1);
    const uintptr_t end = r + size_t(n) * ARENA_SIZE + ARENA_SIZE;
    if (aligned > r) release(raw, aligned - r);
    release(reinterpret_cast<void*>(aligned + size_t(n) * ARENA_SIZE), end - (aligned + size_t(n) * ARENA_SIZE));

    void* d = reserve(size_t(n) * SLOTS_PER_ARENA * sizeof(Page));
    void* a = reserve(size_t(n) * sizeof(Arena));
    if (!d || !a) {
        if (d) release(d, size_t(n) * SLOTS_PER_ARENA * sizeof(Page));
        if (a) release(a, size_t(n) * sizeof(Arena));
        release(reinterpret_cast<void*>(aligned), size_t(n) * ARENA_SIZE);
        return false;
    }
    desc = static_cast<Page*>(d);
    arenas = static_cast<Arena*>(a);
    max_arenas = n;
    size_.store(size_t(n) * ARENA_SIZE, std::memory_order_relaxed);
    base_.store(aligned, std::memory_order_release);
    return true;
}

bool GlobalPool::activate() {
    const uint32_t i = narenas.load(std::memory_order_relaxed);
    if (i >= max_arenas) return false;
    if (!commit(&arenas[i], sizeof(Arena))) return false;
    if (!commit(desc + size_t(i) * SLOTS_PER_ARENA, SLOTS_PER_ARENA * sizeof(Page))) return false;
    arenas[i].init(reinterpret_cast<char*>(base_.load(std::memory_order_relaxed)) + size_t(i) * ARENA_SIZE);
    narenas.store(i + 1, std::memory_order_release);
    return true;
}

int64_t GlobalPool::acquire_run(uint32_t n, uint32_t align) {
    if (!base_.load(std::memory_order_acquire) && !init()) return -1;
    maybe_purge();
    for (;;) {
        const uint32_t cnt = narenas.load(std::memory_order_acquire);
        for (uint32_t i = 0; i < cnt; ++i) {
            Arena& a = arenas[i];
            if (a.free_slots.load(std::memory_order_relaxed) < int32_t(n)) continue;
            const int32_t s = a.claim_run(n, align);
            if (s >= 0) return int64_t(i) * SLOTS_PER_ARENA + s;
        }
        std::lock_guard<std::mutex> g(mu);
        if (narenas.load(std::memory_order_relaxed) != cnt) continue;
        if (!activate()) return -1;
    }
}

void GlobalPool::release_run(uint32_t slot, uint32_t n) {
    arenas[slot / SLOTS_PER_ARENA].release_run(slot % SLOTS_PER_ARENA, n);
    maybe_purge();
}

void GlobalPool::publish_partial(uint32_t bin, uint32_t slot) {
    const uint32_t s = slot % SLOTS_PER_ARENA;
    const uint64_t bit = uint64_t{1} << (s % 64);
    const uint64_t old = arenas[slot / SLOTS_PER_ARENA].partial[bin][s / 64].fetch_or(bit, std::memory_order_release);
    if (!(old & bit)) partial_cnt[bin].fetch_add(1, std::memory_order_relaxed);
}

Page* GlobalPool::claim_partial(uint32_t bin) {
    if (partial_cnt[bin].load(std::memory_order_relaxed) <= 0) return nullptr;
    const uint32_t na = narenas.load(std::memory_order_acquire);
    for (uint32_t a = 0; a < na; ++a) {
        auto* row = arenas[a].partial[bin];
        for (uint32_t w = 0; w < WORDS; ++w) {
            uint64_t bits = row[w].load(std::memory_order_relaxed);
            while (bits) {
                const uint32_t i = std::countr_zero(bits);
                bits &= bits - 1;
                const uint64_t bit = uint64_t{1} << i;
                if (!(row[w].fetch_and(~bit, std::memory_order_acq_rel) & bit)) continue;
                partial_cnt[bin].fetch_sub(1, std::memory_order_relaxed);
                Page* d = desc + (size_t(a) * SLOTS_PER_ARENA + w * 64 + i);
                if (try_lease(d, bin, true)) return d;       // stale hint otherwise: already cleared
            }
        }
    }
    return nullptr;
}

void GlobalPool::maybe_purge() {
    const uint64_t now = now_ms();
    uint64_t last = last_tick.load(std::memory_order_relaxed);
    if (now - last < DECAY_INTERVAL_MS) return;
    if (!last_tick.compare_exchange_strong(last, now)) return;
    const uint32_t n = narenas.load(std::memory_order_acquire);
    for (uint32_t i = 0; i < n; ++i) arenas[i].purge();
}

}
