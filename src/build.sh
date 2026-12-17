#!/bin/sh
# usage: ./build.sh [lib|test|tsan]
SRC="spillway.cpp thread_heap.cpp page.cpp arena.cpp global_pool.cpp platform_backend.cpp giant.cpp"
case "${1:-lib}" in
lib)  g++ -std=c++20 $EXTRA -O3 -DNDEBUG -flto -ftls-model=initial-exec -fPIC -shared -pthread \
          -fvisibility=hidden -fno-plt -static-libstdc++ -static-libgcc -Wno-reorder \
          spillway_shim.cpp $SRC -o libspillway.so ;;
test) g++ -std=c++20 $EXTRA -O2 -g -pthread -Wall -Wno-reorder test.cpp $SRC -o spillway_test && ./spillway_test ;;
tsan) g++ -std=c++20 -O1 -g -fsanitize=thread -pthread -Wno-reorder test.cpp $SRC -o spillway_tsan && ./spillway_tsan ;;
esac
