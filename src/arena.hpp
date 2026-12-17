#pragma once
#include <atomic>
#include <cstdint>
#include "page.hpp"

namespace spillway {

constexpr uint32_t SLOTS_PER_ARENA = 32768;                         // 2 GiB / 64 KiB
constexpr uint32_t WORDS = SLOTS_PER_ARENA / 64;
constexpr size_t   ARENA_SIZE = size_t(SLOTS_PER_ARENA) * SLICE_SIZE;
constexpr uint32_t MAX_ARENAS = 256;
constexpr uint64_t DECAY_INTERVAL_MS = 500;

struct alignas(4096) Arena {
    std::atomic<uint64_t> free_[WORDS];
    std::atomic<uint64_t> committed[WORDS];
    std::atomic<uint64_t> young[WORDS];
    std::atomic<uint64_t> aged[WORDS];
    std::atomic<uint64_t> partial[SIZE_CLASSES][WORDS];   
    std::atomic<int32_t>  free_slots;
    std::atomic<int32_t>  free_committed;
    std::atomic<uint32_t> hint;
    char* base;

    void init(char* b);
    int32_t claim_run(uint32_t n, uint32_t align);        
    void release_run(uint32_t slot, uint32_t n);
    void purge();

private:
    int32_t find_small(uint32_t n, uint32_t align, bool committed_only);
    int32_t find_multi(uint32_t n, bool committed_only);
    int32_t finish(int32_t s, uint32_t n);
    void set_free(uint32_t s, uint32_t n, bool young_bits);
};

}
