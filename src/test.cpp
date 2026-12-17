#include "spillway.hpp"
#include "thread_heap.hpp"
#include "giant.hpp"
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <unistd.h>
#include <vector>
using namespace spillway;
#define CHECK(c) do{ if(!(c)){ printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c); exit(1);} }while(0)

#ifdef __SANITIZE_THREAD__
#define CHECK_RSS(c) ((void)0)   // shadow memory dominates RSS under TSan
#else
#define CHECK_RSS(c) CHECK(c)
#endif

static void fill(void* p, size_t n, unsigned char v) { memset(p, v, n); }
static bool chk(void* p, size_t n, unsigned char v) { auto* c = (unsigned char*)p; return c[0] == v && c[n / 2] == v && c[n - 1] == v; }
static double rss_mib() { long a, b = 0; FILE* f = fopen("/proc/self/statm", "r"); if (fscanf(f, "%ld %ld", &a, &b) != 2) b = 0; fclose(f); return b * sysconf(_SC_PAGESIZE) / 1048576.0; }
static void tick() { usleep(600 * 1000); pool.maybe_purge(); }   // two ticks: young -> aged -> decommit

int main() {
    size_t sizes[] = {0,1,16,100,8192,8193,65536,65537,100000,300000,524288,524289,1<<20,5<<20,20<<20,
                      HUGE_OBJ_SIZE_MAX, HUGE_OBJ_SIZE_MAX + 1, 200ul << 20};
    for (size_t s : sizes) {
        for (int rep = 0; rep < 3; rep++) {
            void* p = allocate(s); CHECK(p); CHECK(((uintptr_t)p & 15) == 0);
            if (s) { fill(p, s, 0xAB); CHECK(chk(p, s, 0xAB)); }
            deallocate(p);
        }
    }
    puts("sizes ok");

    // native alignment
    for (size_t al = 32; al <= MAX_NATIVE_ALIGN; al *= 2)
        for (size_t s : {size_t(1), size_t(24), al, al + 1, size_t(3000), size_t(70000), size_t(600000), size_t(5 << 20)}) {
            void* p = allocate_aligned(s, al); CHECK(p); CHECK(((uintptr_t)p & (al - 1)) == 0);
            fill(p, s, 0x5A); CHECK(chk(p, s, 0x5A)); deallocate(p);
        }
    puts("aligned ok");

    // many live at once, mixed
    std::vector<std::pair<void*, size_t>> v;
    for (int i = 0; i < 200; i++) { size_t s = (i % 7 == 0) ? (600000 + i * 10000) : (i % 3 == 0 ? 200000 : 5000 + i); void* p = allocate(s); CHECK(p); fill(p, s, i); v.push_back({p, s}); }
    for (int i = 0; i < 200; i++) CHECK(chk(v[i].first, v[i].second, (unsigned char)i));
    for (auto& x : v) deallocate(x.first);
    CHECK(thread_heap_ptr->debug_check());

    // same-thread free of many small pages (reclaim-on-free path) and reuse
    { std::vector<void*> b; for (int i = 0; i < 300000; i++) b.push_back(allocate(48));
      for (void* p : b) deallocate(p);
      b.clear();
      for (int i = 0; i < 300000; i++) b.push_back(allocate(48));
      for (void* p : b) deallocate(p); }
    CHECK(thread_heap_ptr->debug_check());

    // cross-thread free of every tier incl. giant
    std::vector<void*> ps; std::vector<size_t> ss = {100, 70000, 300000, 2 << 20, 25 << 20, 50 << 20, 200ul << 20};
    for (size_t s : ss) { void* p = allocate(s); CHECK(p); fill(p, s, 7); ps.push_back(p); }
    std::thread t([&] { for (void* p : ps) deallocate(p); }); t.join();
    for (int i = 0; i < 4; i++) { void* p = allocate(25 << 20); CHECK(p); fill(p, 25 << 20, 3); deallocate(p); }
    CHECK(thread_heap_ptr->debug_check());

    // thread allocates and exits holding live blocks; main frees them (detached pages)
    { std::vector<void*> blk(100000);
      std::thread t2([&] { for (auto& p : blk) { p = allocate(64); *(char*)p = 9; } });
      t2.join();
      for (void* p : blk) { CHECK(*(char*)p == 9); deallocate(p); }
      for (int i = 0; i < 1000; i++) { void* p = allocate(64); CHECK(p); deallocate(p); } }
    CHECK(thread_heap_ptr->debug_check());

    // a thread that only frees (no malloc): gets a heap after a few frees and batches them
    { std::vector<void*> blk(200000);
      for (auto& p : blk) { p = allocate(64); *(char*)p = 5; }
      std::thread t4([&] { for (void* p : blk) { CHECK(*(char*)p == 5); deallocate(p); } });
      t4.join();
      for (int i = 0; i < 200000; i++) { void* p = allocate(64); CHECK(p); deallocate(p); } }
    CHECK(thread_heap_ptr->debug_check());

    // stress: blocks swapped between threads through shared slots, so most frees are remote
    constexpr int SLOTS = 4096;
    static std::atomic<void*> slots[SLOTS];
    std::vector<std::thread> th; std::atomic<int> bad{0};
    for (int t = 0; t < 8; t++) th.emplace_back([&, t] {
        unsigned r = t * 7 + 1;
        for (int i = 0; i < 200000; i++) {
            r = r * 1664525u + 1013904223u;
            size_t s; switch (r % 6) { case 0: s = r % 200 + 2; break; case 1: s = r % 60000 + 1; break; case 2: s = r % 500000 + 1; break;
                                       case 3: s = (r >> 8) % 6000 + 1; break; case 4: s = (r % 50 == 0) ? 600000 + r % (3 << 20) : 64; break; default: s = r % 3000 + 1; }
            if (s < 16) s = 16;
            char* p = (char*)allocate(s); if (!p) { bad += 1000; continue; }
            *(size_t*)p = s; p[s / 2] = 3; p[s - 1] = 2;
            int k = (r >> 12) % SLOTS;
            char* old = (char*)slots[k].exchange(p, std::memory_order_acq_rel);
            if (old) { size_t n = *(size_t*)old; if (n < 16 || n > (8u << 20) || old[n - 1] != 2 || old[n / 2] != 3) bad += 1; deallocate(old); }
        } });
    for (auto& x : th) x.join();
    for (auto& s : slots) if (void* p = s.exchange(nullptr)) deallocate(p);
    printf("stress bad=%d\n", bad.load()); CHECK(bad == 0);

    // memory goes back to the OS while the thread is alive, and detached pages are reused
    tick(); tick(); tick();
    { double r0 = rss_mib(); std::vector<void*> b; b.reserve(4 << 20);
      for (int i = 0; i < (4 << 20); i++) { char* p = (char*)allocate(64); p[0] = 1; b.push_back(p); }
      double r1 = rss_mib(); for (void* p : b) deallocate(p); std::vector<void*>().swap(b);
      tick(); tick(); tick();
      double r2 = rss_mib();
      printf("rss: start %.0f  allocated %.0f  freed+decay %.0f MiB\n", r0, r1, r2);
      CHECK_RSS(r1 - r0 > 200); CHECK_RSS(r2 - r0 < 64); }
    { std::vector<void*> b(1 << 22);
      std::thread t3([&] { for (auto& p : b) { p = allocate(64); *(char*)p = 1; } }); t3.join();
      double r1 = rss_mib(); for (void* p : b) deallocate(p);
      for (auto& p : b) { p = allocate(64); *(char*)p = 1; }
      double r2 = rss_mib(); printf("reuse: %.0f -> %.0f MiB\n", r1, r2); CHECK_RSS(r2 - r1 < 32);
      for (void* p : b) deallocate(p);
      tick(); tick(); tick(); printf("after decay: %.0f MiB\n", rss_mib()); }
    CHECK(thread_heap_ptr->debug_check());
    puts("ALL OK");
}
