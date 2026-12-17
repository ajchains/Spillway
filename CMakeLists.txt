cmake_minimum_required(VERSION 3.16)
project(spillway LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Threads REQUIRED)

add_library(spillway SHARED
    src/spillway_shim.cpp
    src/spillway.cpp
    src/thread_heap.cpp
    src/page.cpp
    src/arena.cpp
    src/global_pool.cpp
    src/platform_backend.cpp
    src/giant.cpp
)

set_target_properties(spillway PROPERTIES
    CXX_VISIBILITY_PRESET hidden
    INTERPROCEDURAL_OPTIMIZATION TRUE
)

target_compile_options(spillway PRIVATE
    -ftls-model=initial-exec
    -fno-plt
    -Wno-reorder
)

target_link_options(spillway PRIVATE
    -static-libstdc++
    -static-libgcc
)

target_link_libraries(spillway PRIVATE Threads::Threads)