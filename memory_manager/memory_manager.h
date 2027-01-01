#ifndef MEMORY_MANAGER_HEADER
#define MEMORY_MANAGER_HEADER

#include <stddef.h>

void* safe_malloc(size_t size);
void global_cleanup();
void safe_free(void* ptr);
void* safe_realloc(void* ptr, size_t newsize);
#endif