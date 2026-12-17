<h1 align="center">Spillway</h1>

<p align="center">
  <b>A fast, general-purpose, multithreaded memory allocator for Linux.</b><br>
  A drop-in <code>malloc</code> replacement loaded with <code>LD_PRELOAD</code>: lock-free hot paths,<br>
  side-table metadata, and memory that goes back to the OS while your threads keep running.
</p>

<p align="center">
  <img alt="Linux" src="https://img.shields.io/badge/platform-Linux-informational">
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-blue">
  <img alt="GCC 10+" src="https://img.shields.io/badge/GCC-%E2%89%A5%2010-blue">
</p>

<p align="center">
  <a href="#results">Results</a> ·
  <a href="#architecture">Architecture</a> ·
  <a href="#requirements">Requirements</a> ·
  <a href="#using-spillway">Usage</a> ·
  <a href="#reproducing-the-benchmarks">Reproduce</a> ·
  <a href="#limitations">Limitations</a>
</p>


## Highlights

- **Drop-in.** Exports `malloc`, `free`, `calloc`, `realloc`, `reallocarray`, `memalign`, `posix_memalign`, `aligned_alloc`, `valloc`, `pvalloc` and `malloc_usable_size`. Nothing else is exported.
- **Lock-free hot paths.** A local `malloc`/`free` is a handful of plain loads and stores on thread-owned memory. A remote free is a single CAS.
- **Side-table metadata.** Page descriptors live outside the heap, so user blocks carry no headers and finding the owner of any pointer is a shift and an index.
- **One CAS per contested transition.** A page's remote free list and its lifecycle state share one 64-bit word, so exactly one thread wins every state change that can race (retire, detach, publish).
- **No abandoned memory.** When a thread exits it releases every page it holds. Blocks still alive in those pages are freed later by whichever thread gets to them, and the page returns to the pool when the last one goes.
- **Returns memory to the OS.** Free slices are decommitted in the background after a short decay period, while the owning threads keep running.

## Results

Spillway compared against jemalloc, mimalloc, tcmalloc, snmalloc and glibc malloc using [mimalloc-bench](https://github.com/daanx/mimalloc-bench). 15 workloads, 16 threads, mean of 3 runs. Each figure is the geometric mean over all workloads, relative to Spillway = 1.00× (lower is better).

<p align="center">
  <img alt="Geometric-mean Wall Clock" src="/bench/results/t16_r3/plots/geomean_time.png" width="720">
</p>

**Reading the numbers.** Spillway is in the leading group on speed, within about 7% of the fastest (snmalloc), and has the lowest average memory footprint of the six, essentially tied with tcmalloc. With 3 runs per cell, gaps of a few percent (Spillway against mimalloc, or the 1.4% memory gap to tcmalloc) are within noise and should not be read as a ranking. tcmalloc's time score is driven by two workloads: it took 8.9 s on `sh8benchN` and 49.2 s on `xmalloc-testN`, against at most 1.3 s for every other allocator on those two. Geometric means compare ratios, not seconds, so short benchmarks (under 0.1 s, such as `cache-scratchN` and `cache-thrashN`) weigh as much as long ones.

**Where Spillway is stronger and weaker.**

- **Stronger: `rptestN`.** The fastest of the six at 0.36 s, against 0.45 s for the next best (snmalloc).
- **Stronger: `xmalloc-testN`** (producer/consumer, nearly every free is remote). The lowest peak RSS at 17 MiB, against 25 MiB for snmalloc and 41-60 MiB for the others, and second place on time.
- **Stronger: `mstressN`, `redis`.** Within a few percent of the fastest.
- **Weaker: `larsonN` and `larsonN-sized`.** About 14-21% slower than jemalloc (1.98 s and 2.00 s against 1.73 s and 1.65 s).
- **Weaker: `alloc-test1`.** About 14% slower than tcmalloc (2.66 s against 2.33 s).
- **Weaker: `mstressN` memory.** 836 MiB peak, against 294 MiB for tcmalloc and 301 MiB for jemalloc. This is the largest gap in the suite, and `rptestN` also uses more memory than the others (89 MiB against 52-85 MiB).

<p align="center">
  <img alt="Geometric-mean peak RSS" src="/bench/results/t16_r3/plots/geomean_rss.png" width="720">
</p>

Every individual benchmark, with standard deviation across runs. Wall-clock time:

![wall-clock time per benchmark](/bench/results/t16_r3/plots/bench_time.png)

Peak RSS:

![peak RSS per benchmark](/bench/results/t16_r3/plots/bench_rss.png)

**Setup.** The suite is [mimalloc-bench](https://github.com/daanx/mimalloc-bench), pinned as a submodule. A trailing `N` in a benchmark name means it ran with the configured thread count (16), and `1` means single-threaded. The workloads are `larsonN`, `larsonN-sized`, `mstressN`, `glibc-thread`, `redis`, `sh6benchN`, `sh8benchN`, `alloc-test1`, `alloc-testN`, `xmalloc-testN`, `rptestN`, `cache-scratch1`, `cache-scratchN`, `cache-thrash1` and `cache-thrashN`. Every allocator is loaded with `LD_PRELOAD`; the competitors are the versions that mimalloc-bench's own build script fetches. Metrics are wall-clock time and peak resident set size as reported by the suite. The machine is described in [`docs/cpu_info.txt`](docs/cpu_info.txt), the full write-up is in [`docs/bench_16.md`](docs/bench_16.md), and the raw numbers are in [`bench/results/t16_r3/benchres.csv`](bench/results/t16_r3/benchres.csv).

## Architecture

<p align="center">
  <img alt="Spillway architecture: application threads, C shim, core API, thread heaps, global pool and arenas, giant tier, platform backend" src="docs/spillway.svg" width="640">
</p>

A request flows top to bottom. The shim's `malloc`/`free` fast paths work directly on the calling thread's heap; only misses, remote frees and large requests go further down. Dotted arrows are background or rare paths.

| Component | Role |
|---|---|
| **C shim** | The only exported symbols. `malloc` and `free` are straight-line fast paths; calloc, realloc, the `memalign` family and `malloc_usable_size` are built on top. Alignments above 64 KiB become a plain `mmap`ed block with a small header. On `free`, it decides who owns a pointer. |
| **Core API** | `allocate`, `allocate_aligned` and `deallocate`. Routes each request by size tier and creates the thread's heap on first use. |
| **ThreadHeap** | The per-thread cache. For each of 61 size classes it keeps a queue of pages that can serve an allocation and a queue of full pages, plus a remote-free batch and a short list of empty pages kept briefly. It leases pages from the pool and owns nothing else. |
| **GlobalPool** | One reserved address range (up to 512 GiB), the page-descriptor table, and the per-size-class partial pool. Hands out and takes back runs of slots. Its only mutex guards one-time initialisation and activating a new arena. |
| **Arenas** | 2 GiB each, 32,768 slots of 64 KiB, tracked by four bitmaps (free, committed, young, aged). Finding a run is a bit search that prefers slots that are already committed. |
| **Page descriptors** | One 256-byte `Page` per slot in a side table, including a 64-bit control word that holds the remote free list and the lifecycle state. |
| **Giant tier** | Requests above 128 MiB get a dedicated 32 MiB-aligned mapping with a header in its first slice, tracked by a lock-free registry of 4096 slots. |
| **Platform backend** | A thin wrapper over `mmap`, `mprotect`, `madvise` and `munmap`, plus a coarse clock, unique thread ids and the thread-exit hook. |

### How it works

**Allocation.** `malloc` reads the thread's heap, maps the size to one of 61 classes with a table lookup, and takes the head page of that class's queue. It pops the page's local free list, or else advances its bump frontier; both are plain loads and stores. Only when the page has neither does it fall to the slow path: flush the remote-free batch, collect the page's remote frees, rescan retained full pages, claim a partially used page from the pool, and finally take fresh slots from an arena. Anything above 512 KiB (up to 128 MiB) is a single block on a run of whole slots; above that it is a giant.

**Free.** The shim finds the page by indexing the descriptor table with `(ptr - base) / 64 KiB`. If this thread holds the lease, the block goes onto the page's local free list with plain stores. Otherwise it is a remote free: if the page is detached and this thread was its previous lessee (under a per-class cap), it leases the page back so later frees are local; in every other case the block is pushed onto the page's remote list with one CAS. For small blocks, consecutive frees to the same foreign page are chained locally (up to 32) and published together. A thread that only frees gets its own heap after a few frees so it can batch.

**Page ownership.** A page is leased to at most one thread heap, never owned for good. A heap lets go of a page when it is full and the heap already keeps its quota of full pages, or when the thread exits. A different heap picks it up by claiming it from the partial pool during an allocation slow path, not by freeing into it.

**Returning memory to the OS.** Freed slots are marked young. On each decay tick (500 ms) young slots age, and slots that stay free for a further tick are decommitted with `madvise(MADV_DONTNEED)` followed by `mprotect(PROT_NONE)`. A freed run that is reallocated before then is reused without any system call.

### Page lifecycle

A page is always in one of four states, stored in its control word together with the remote free list. Transitions that can race with other threads (detach, reclaim, retiring on a remote free) are a single CAS on that word, so exactly one thread wins each.

```mermaid
---
config:
  theme: neutral
---
flowchart TB
    FREE("<b>FREE</b><br>slots idle in the arena")
    LEASED("<b>LEASED</b><br>owned by one ThreadHeap")
    DETACHED("<b>DETACHED</b><br>no owner")
    RETIRING("<b>RETIRING</b><br>Sending back to arena")

    FREE -- "fresh_page" --> LEASED
    LEASED -- "detach:<br>eviction or thread exit" --> DETACHED
    DETACHED -- "reclaim on free" --> LEASED
    DETACHED -- "remote free<br>of last block" --> RETIRING
    LEASED -- "detach,<br>no live blocks" --> RETIRING
    LEASED -- "last local free" --> FREE
    RETIRING -- "slots back to arena" --> FREE
```

- **LEASED**: owned by one thread heap, which allocates and frees in it with no atomics. Frees from other threads are pushed onto the page's remote list with one CAS and collected by the owner in O(1).
- **DETACHED**: the owner has let go of the page (eviction or thread exit) but blocks are still live. Remote frees keep landing in the control word. When at most half the blocks are live, the page is published in a per-size-class partial pool for other threads to lease.
- **RETIRING**: the last block was freed. The thread that did it returns the slots to the arena.

### Size tiers

| Tier | Request size | Backing |
|---|---|---|
| small | up to 8 KiB | 1-slot (64 KiB) pages, split into blocks |
| medium | up to 64 KiB | 8-slot pages, aligned |
| large | up to 512 KiB | 64-slot pages |
| huge | up to 128 MiB | one run of whole slots, a single block |
| giant | above 128 MiB | dedicated mapping, 32 MiB aligned, own `munmap` |

Small, medium and large requests are rounded to one of 61 size classes. Alignments up to 64 KiB are served natively; larger alignments fall back to a plain `mmap`ed block with a small header.

### Memory layout

All pages come from a single reserved region, divided into **arenas** of 2 GiB. Each arena is 32,768 **slots** of 64 KiB, tracked by bitmaps: which slots are free, which are committed, and which have been free for one or two decay ticks. Pointer ownership is one range check, and the page that owns a pointer is found by indexing the descriptor table with `(ptr - base) / 64 KiB`.

Each slot has a 256-byte `Page` descriptor in a separate table, split into three cache lines: the shared control word (the target of every remote free), read-mostly fields (read by every free from any thread), and owner-hot fields (written only by the thread that holds the page).

## Requirements

- **Linux.** The backend uses `mmap`, `mprotect` and `madvise`.
- **GCC 10 or newer** (C++20) and **CMake 3.16+**.
- A **dynamically linked** program to run under it. Spillway is loaded with `LD_PRELOAD`.
- Enough **virtual address space** for the up-front reservation (up to 512 GiB, halved until it succeeds).

## Build

```bash
git clone --recurse-submodules <repo-url>
cd spillway
cmake -S . -B build
cmake --build build -j"$(nproc)"
```

This produces `build/libspillway.so`.

## Using Spillway

Preload the library into any dynamically linked program:

```bash
LD_PRELOAD=$PWD/build/libspillway.so ./your_program
```

It works the same way for interpreters and multi-threaded servers:

```bash
LD_PRELOAD=$PWD/build/libspillway.so python3 app.py
```

To check that it is actually loaded, look for it in the process's memory map. This prints nothing without the preload:

```bash
LD_PRELOAD=$PWD/build/libspillway.so grep libspillway /proc/self/maps
```

### Tuning

Compile-time constants. Edit the header and rebuild.

| Constant | Default | Defined in | Meaning |
|---|---|---|---|
| `SLICE_SIZE` | 64 KiB | `page.hpp` | arena slot size, the smallest page |
| `MAX_ARENAS` | 256 | `arena.hpp` | arenas reserved (2 GiB each) |
| `DECAY_INTERVAL_MS` | 500 | `arena.hpp` | decay tick length |
| `RETAIN_FULL` | 2 | `thread_heap.hpp` | full pages a thread keeps leased per size class |
| `RECLAIM_CAP` | 32 | `thread_heap.hpp` | pages per class a thread may re-lease from `free()` |
| `REMOTE_BATCH` | 32 | `thread_heap.hpp` | max remote frees chained per CAS |
| `HEAPLESS_FREES_BEFORE_HEAP` | 64 | `thread_heap.hpp` | frees before a malloc-less thread gets a heap |

## Reproducing the benchmarks

mimalloc-bench is included as a git submodule, so clone with submodules (see [Build](#build)), then:

```bash
bench/run-bench.sh -t 16 -r 3
```

`-t` is the number of threads and `-r` the number of repeats (defaults 16 and 3). The script builds `libspillway.so`, installs the competing allocators and benchmark programs (pass `-s` to skip this on later runs), applies [`bench/sp-bench.patch`](bench/sp-bench.patch) to register Spillway as allocator `sp`, runs everything, and writes `benchres.csv` plus raw logs to `bench/results/t<threads>_r<repeats>/`.

**Results format.** `benchres.csv` has one whitespace-separated row per run:

```
<test> <alloc> <elapsed> <peak_rss_kib> <user> <sys> <page-faults> <page-reclaims>
```

**Charts** are generated from that CSV (requires `matplotlib` and `numpy`):

```bash
python3 bench/plot.py bench/results/t16_r3
```

This writes per-benchmark time and peak-RSS charts and geometric-mean rankings, normalised to Spillway = 1.00×, to `plots/` next to the CSV.

> [!NOTE]
> The first run builds jemalloc, mimalloc, tcmalloc, snmalloc and the benchmark programs, so it needs their build dependencies. See the mimalloc-bench documentation.

## Limitations

- **Linux only.** There is no other platform backend.
- **LD_PRELOAD only.** The library is built with the `initial-exec` TLS model so the hot path can read the thread heap directly from `%fs`. It must be loaded at program start and cannot be `dlopen()`ed late.
- **Large virtual reservation.** At startup Spillway reserves up to 512 GiB of address space as `PROT_NONE` (256 arenas of 2 GiB), plus the page-descriptor table. Nothing is committed until used, and the reservation is halved until it succeeds, but a strict `ulimit -v` will shrink the heap accordingly.
- **Bounded heap.** Small, medium, large and huge allocations together are limited by that reservation (up to 512 GiB). Giant allocations are mapped separately.
- **Higher peak memory on some patterns.** For example 836 MiB on `mstressN` against about 300 MiB for jemalloc and tcmalloc.
- **`realloc` never shrinks in place.** A request that fits the block's usable size returns the same pointer and keeps the whole block.
- **Memory returns to the OS on a delay.** Free slots are decommitted after one to two 500 ms decay ticks, not immediately.

## Repository layout

```
src/                 allocator sources and the LD_PRELOAD shim
bench/               run-bench.sh, sp-bench.patch, plot.py, results
docs/                benchmark write-up and machine description
mimalloc-bench/      benchmark suite (submodule)
spillway.svg         architecture diagram
CMakeLists.txt       build
```

## Acknowledgements

Benchmarks use [mimalloc-bench](https://github.com/daanx/mimalloc-bench) and compare against [jemalloc](https://github.com/jemalloc/jemalloc), [mimalloc](https://github.com/microsoft/mimalloc), [tcmalloc](https://github.com/gperftools/gperftools) and [snmalloc](https://github.com/microsoft/snmalloc).