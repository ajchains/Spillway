#pragma once

#include <cstddef>

namespace spillway {

void* allocate(std::size_t size);
void* allocate_aligned(std::size_t size, std::size_t align);   // power of two <= 64 KiB
void deallocate(void* ptr);

}
