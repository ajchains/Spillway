#pragma once

#include <cstddef>

namespace spillway {

constexpr std::size_t GIANT_ALIGN = std::size_t(32) * 1024 * 1024;

void*       giant_alloc(std::size_t size);
void        giant_free(void* p);                   
bool        giant_owns(const void* p);             
std::size_t giant_usable(const void* p);

}
