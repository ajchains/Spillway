#pragma once

#include <cstddef>
#include <cstdint>

namespace spillway {

void* reserve(std::size_t size);
bool commit(void* addr, std::size_t size);
bool decommit(void* addr, std::size_t size);
bool release(void* addr, std::size_t size);

bool reset_pages(void* addr, std::size_t size);

uint64_t now_ms();
uint64_t get_numeric_thread_id() noexcept;
void register_thread_exit_callback(void (*cleanup)(void*), void* arg);    
    
} 