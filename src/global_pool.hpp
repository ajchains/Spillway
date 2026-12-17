#pragma once
#include <atomic>
#include <mutex>
#include "arena.hpp"
#include "page.hpp"
#include "platform_backend.hpp"

namespace spillway {

struct GlobalPool {
    
    constexpr GlobalPool() = default;

    std::atomic<uintptr_t> base_{0};
    std::atomic<size_t>    size_{0};
    Page*  desc = nullptr;          // one Page per slot
    Arena* arenas = nullptr;
    uint32_t max_arenas = 0;
    std::atomic<uint32_t> narenas{0};

    bool owns(const void* p) const {
        return uintptr_t(p) - base_.load(std::memory_order_relaxed) < size_.load(std::memory_order_relaxed);
    }
    char* slot_addr(uint32_t slot) const {
        return reinterpret_cast<char*>(base_.load(std::memory_order_relaxed)) + size_t(slot) * SLICE_SIZE;
    }
    Page* page_of(const void* p) const {
        const uint32_t s = uint32_t((uintptr_t(p) - base_.load(std::memory_order_relaxed)) / SLICE_SIZE);
        Page* d = desc + s;
        const uint32_t h = d->run_head;
        return h == s ? d : desc + h;
    }

    int64_t acquire_run(uint32_t n_slots, uint32_t align_slots);   
    void    release_run(uint32_t slot, uint32_t n_slots);
    void    publish_partial(uint32_t bin, uint32_t slot);
    Page*   claim_partial(uint32_t bin);                           
    void    maybe_purge();

private:
    std::mutex mu;
    std::atomic<uint64_t> last_tick{0};
    std::atomic<int32_t>  partial_cnt[SIZE_CLASSES] = {};

    bool init();
    bool activate();                                               
};

bool try_lease(Page* d, uint32_t bin, bool pooled);

extern GlobalPool pool;

}
