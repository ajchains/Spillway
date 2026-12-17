#include "arena.hpp"
#include "platform_backend.hpp"
#include <algorithm>
#include <bit>

namespace spillway {

namespace {
inline uint64_t run_mask(uint32_t n) { return n >= 64 ? ~uint64_t{0} : (uint64_t{1} << n) - 1; }

inline bool take_exact(std::atomic<uint64_t>& w, uint64_t m) {
    uint64_t cur = w.load(std::memory_order_relaxed);
    while ((cur & m) == m)
        if (w.compare_exchange_weak(cur, cur & ~m, std::memory_order_acquire, std::memory_order_relaxed)) return true;
    return false;
}

inline uint64_t take_any(std::atomic<uint64_t>& w, uint64_t m) {
    uint64_t cur = w.load(std::memory_order_relaxed);
    while (cur & m)
        if (w.compare_exchange_weak(cur, cur & ~m, std::memory_order_acquire, std::memory_order_relaxed)) return cur & m;
    return 0;
}

// Next run of set bits in `bits`: returns start, sets len.
inline uint32_t next_run(uint64_t bits, uint32_t& len) {
    uint32_t b = std::countr_zero(bits);
    uint64_t sh = bits >> b;
    len = ~sh == 0 ? 64 - b : std::countr_zero(~sh);
    return b;
}
}

void Arena::init(char* b) {
    base = b;
    for (auto& w : free_) w.store(~uint64_t{0}, std::memory_order_relaxed);
    free_slots.store(SLOTS_PER_ARENA, std::memory_order_relaxed);
}

int32_t Arena::find_small(uint32_t n, uint32_t align, bool cmt) {
    const uint64_t bm = run_mask(n);
    const uint32_t h = hint.load(std::memory_order_relaxed);
    for (uint32_t k = 0; k < WORDS; ++k) {
        const uint32_t w = (h + k) & (WORDS - 1);
        uint64_t av = free_[w].load(std::memory_order_relaxed);
        if (cmt) av &= committed[w].load(std::memory_order_relaxed);
        if (!av) continue;
        int32_t got = -1;
        if (n == 1) {
            for (; av; av &= av - 1) {
                uint32_t b = std::countr_zero(av);
                if (take_exact(free_[w], uint64_t{1} << b)) { got = int32_t(w * 64 + b); break; }
            }
        } else {
            for (uint32_t st = 0; st + n <= 64; st += align) {
                uint64_t m = bm << st;
                if ((av & m) == m && take_exact(free_[w], m)) { got = int32_t(w * 64 + st); break; }
            }
        }
        if (got >= 0) {
            if (w != h) hint.store(w, std::memory_order_relaxed);
            return got;
        }
    }
    return -1;
}

int32_t Arena::find_multi(uint32_t n, bool cmt) {
    const uint32_t full = n / 64, rem = n % 64, nw = full + (rem != 0);
    auto need = [&](uint32_t i) { return i < full ? ~uint64_t{0} : run_mask(rem); };
    auto avail = [&](uint32_t w) {
        uint64_t av = free_[w].load(std::memory_order_relaxed);
        return cmt ? av & committed[w].load(std::memory_order_relaxed) : av;
    };
    for (uint32_t w0 = 0; w0 + nw <= WORDS;) {
        uint32_t i = 0;
        for (; i < nw; ++i)
            if ((avail(w0 + i) & need(i)) != need(i)) break;
        if (i < nw) { w0 += i + 1; continue; }
        uint32_t j = 0;
        for (; j < nw; ++j)
            if (!take_exact(free_[w0 + j], need(j))) break;
        if (j == nw) return int32_t(w0 * 64);
        for (uint32_t r = 0; r < j; ++r) free_[w0 + r].fetch_or(need(r), std::memory_order_release);
        ++w0;
    }
    return -1;
}

// Commit whatever part of the claimed run is not yet backed. Rolls the claim back on failure.
int32_t Arena::finish(int32_t s, uint32_t n) {
    int32_t already = 0;
    const uint32_t end = uint32_t(s) + n;
    for (uint32_t pos = uint32_t(s); pos < end;) {
        const uint32_t w = pos / 64, b = pos % 64, cnt = std::min(64 - b, end - pos);
        const uint64_t mask = run_mask(cnt) << b;
        const uint64_t cm = committed[w].load(std::memory_order_relaxed);
        already += std::popcount(cm & mask);
        uint64_t need = mask & ~cm;
        while (need) {
            uint32_t len, rb = next_run(need, len);
            if (!commit(base + size_t(w * 64 + rb) * SLICE_SIZE, size_t(len) * SLICE_SIZE)) {
                set_free(uint32_t(s), n, false);
                return -1;
            }
            const uint64_t rm = run_mask(len) << rb;
            committed[w].fetch_or(rm, std::memory_order_relaxed);
            need &= ~rm;
        }
        pos += cnt;
    }
    free_slots.fetch_sub(int32_t(n), std::memory_order_relaxed);
    free_committed.fetch_sub(already, std::memory_order_relaxed);
    return s;
}

int32_t Arena::claim_run(uint32_t n, uint32_t align) {
    if (free_committed.load(std::memory_order_relaxed) > 0) {
        int32_t s = n <= 64 ? find_small(n, align, true) : find_multi(n, true);
        if (s >= 0) return finish(s, n);
    }
    int32_t s = n <= 64 ? find_small(n, align, false) : find_multi(n, false);
    return s >= 0 ? finish(s, n) : -1;
}

void Arena::set_free(uint32_t s, uint32_t n, bool young_bits) {
    const uint32_t end = s + n;
    for (uint32_t pos = s; pos < end;) {
        const uint32_t w = pos / 64, b = pos % 64, cnt = std::min(64 - b, end - pos);
        const uint64_t mask = run_mask(cnt) << b;
        if (young_bits) young[w].fetch_or(mask, std::memory_order_relaxed);
        free_[w].fetch_or(mask, std::memory_order_release);
        pos += cnt;
    }
}

void Arena::release_run(uint32_t slot, uint32_t n) {
    set_free(slot, n, true);
    free_slots.fetch_add(int32_t(n), std::memory_order_relaxed);
    free_committed.fetch_add(int32_t(n), std::memory_order_relaxed);
}

void Arena::purge() {
    for (uint32_t w = 0; w < WORDS; ++w) {
        const uint64_t m = aged[w].load(std::memory_order_relaxed) &
                           free_[w].load(std::memory_order_relaxed) &
                           committed[w].load(std::memory_order_relaxed);
        if (m) {
            const uint64_t take = take_any(free_[w], m);     // hold the slots while decommitting
            uint64_t cleared = 0;
            for (uint64_t t = take; t;) {
                uint32_t len, rb = next_run(t, len);
                const uint64_t rm = run_mask(len) << rb;
                if (decommit(base + size_t(w * 64 + rb) * SLICE_SIZE, size_t(len) * SLICE_SIZE)) cleared |= rm;
                t &= ~rm;
            }
            if (take) {
                committed[w].fetch_and(~cleared, std::memory_order_relaxed);
                free_[w].fetch_or(take, std::memory_order_release);
                free_committed.fetch_sub(std::popcount(cleared), std::memory_order_relaxed);
            }
        }
        aged[w].store(young[w].exchange(0, std::memory_order_relaxed), std::memory_order_relaxed);
    }
}

}
