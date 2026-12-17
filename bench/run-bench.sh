#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(git -C "$SCRIPT_DIR" rev-parse --show-toplevel)"
MB_DIR="$REPO_ROOT/mimalloc-bench"
PATCH_FILE="$REPO_ROOT/bench/sp-bench.patch"
[ -f "$SCRIPT_DIR/sp-bench.patch" ] && PATCH_FILE="$SCRIPT_DIR/sp-bench.patch"
RESULTS_DIR="$REPO_ROOT/bench/results"


t=16
r=3
skip_install=0

while getopts "t:r:s" opt; do
  case $opt in
    t) t="$OPTARG" ;;
    r) r="$OPTARG" ;;
    s) skip_install=1 ;;
    *) echo "Usage: $0 [-t threads] [-r repeats] [-s (skip allocator/bench install)]" >&2; exit 1 ;;
  esac
done

if ! [[ "$t" =~ ^[1-9][0-9]*$ && "$r" =~ ^[1-9][0-9]*$ ]]; then
    echo "error: -t and -r must be positive integers (got t=$t, r=$r)" >&2
    exit 1
fi

RESULTS_DIR="$REPO_ROOT/bench/results/t${t}_r${r}"

# 1. Ensure the submodule is initialized
git -C "$REPO_ROOT" submodule update --init --recursive mimalloc-bench

# 2. Build libspillway.so
if [ -f "$REPO_ROOT/CMakeLists.txt" ]; then
    cmake -S "$REPO_ROOT" -B "$REPO_ROOT/build" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$REPO_ROOT/build" -j"$(nproc)"
elif [ -f "$REPO_ROOT/src/build.sh" ]; then
    (cd "$REPO_ROOT/src" && ./build.sh lib)
fi

# 3. Install external allocators and benchmark suites (skip with -s)
if [ "$skip_install" -eq 0 ]; then
    (
        cd "$MB_DIR"
        ./build-bench-env.sh je mi tc sn bench redis rocksdb
    )
fi

# 4. Apply sp-bench.patch idempotently
if git -C "$MB_DIR" apply --check "$PATCH_FILE" 2>/dev/null; then
    git -C "$MB_DIR" apply "$PATCH_FILE"
elif ! git -C "$MB_DIR" apply --reverse --check "$PATCH_FILE" 2>/dev/null; then
    echo "error: failed to apply $PATCH_FILE" >&2
    exit 1
fi

# 5. Clear stale outputs and run all benchmarks in a single bench.sh invocation
rm -f "$MB_DIR/out/bench/benchres.csv"* "$MB_DIR/out/bench/"*-out.txt*

(
    cd "$MB_DIR/out/bench"
    ../../bench.sh -j="$t" -r="$r" \
        sp je mi tc sn sys \
        larson larson-sized mstress glibc-thread \
        redis rocksdb \
        sh6bench sh8bench alloc-test xmalloc-test rptest \
        cscratch cthrash
)

# 6. Move CSV summary and raw logs into <repo>/bench/results/t<t>_r<r>
mkdir -p "$RESULTS_DIR"
shopt -s nullglob
result_files=(
    "$MB_DIR/out/bench/benchres.csv"*
    "$MB_DIR/out/bench/"*-out.txt*
)
if [ ${#result_files[@]} -gt 0 ]; then
    mv "${result_files[@]}" "$RESULTS_DIR/"
fi

echo "Results moved to $RESULTS_DIR"