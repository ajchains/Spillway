#include "platform_backend.hpp"
#include <sys/mman.h>
#include <time.h>
#include <atomic>
#include <pthread.h>
#include <unistd.h>     

namespace spillway {

void* reserve(std::size_t size) {

    void* reserved_addr = mmap(
        nullptr, 
        size,
        PROT_NONE,
        MAP_PRIVATE | MAP_ANON | MAP_NORESERVE,
        -1,
        0
    );

    if (reserved_addr == MAP_FAILED) return nullptr;

    return reserved_addr;
}

bool commit(void* addr, std::size_t size) {
    if(mprotect(addr, size, PROT_READ | PROT_WRITE) != 0) {
        return false;
    }
    return true;
}

bool decommit(void* addr, std::size_t size) {
    if (madvise(addr, size, MADV_DONTNEED) != 0)
        return false;

    if (mprotect(addr, size, PROT_NONE) != 0)
        return false;

    return true;
}

bool reset_pages(void* addr, std::size_t size) {
    return madvise(addr, size, MADV_DONTNEED) == 0;
}

bool release(void* addr, std::size_t size) {
    return munmap(addr, size) == 0; 
}

uint64_t now_ms() {
    timespec ts;
    clock_gettime(CLOCK_MONOTONIC_COARSE, &ts);
    return uint64_t(ts.tv_sec) * 1000 + uint64_t(ts.tv_nsec) / 1000000;
}

// Ids come from a global counter starting at 1: never 0 (0 means "unowned"
// in Segment::owner_thread_id) and never reused, unlike OS thread ids.
uint64_t get_numeric_thread_id() noexcept {
    static std::atomic<uint64_t> next_id{1};
    thread_local uint64_t id = 0;
    if (id == 0) id = next_id.fetch_add(1, std::memory_order_relaxed);
    return id;
}

namespace {
    pthread_key_t exit_key;
    std::atomic<void (*)(void*)> cleanup_fn{nullptr};
    pthread_once_t key_once = PTHREAD_ONCE_INIT;

    void key_destructor(void* arg) {
        if (auto fn = cleanup_fn.load(std::memory_order_relaxed)) fn(arg);
    }

    void make_key() {
        pthread_key_create(&exit_key, key_destructor);
    }
}

void register_thread_exit_callback(void (*cleanup)(void*), void* arg) {
    pthread_once(&key_once, make_key);
    cleanup_fn.store(cleanup, std::memory_order_relaxed);   // same value from every thread; atomic to avoid a data race
    pthread_setspecific(exit_key, arg);
}
}