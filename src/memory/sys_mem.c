#include "memory/sys_mem.h"

#include <sys/mman.h>
#include <unistd.h>

#include <string.h>

void* vx_mem_map(size_t size) {
    if (size == 0) {
        return NULL;
    }
    void* p = mmap(NULL, size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (p == MAP_FAILED) {
        return NULL;
    }
    return p;
}

// temporary btw
void* vx_mem_reserve(size_t size) {
    if (size == 0) {
        return NULL;
    }
    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#ifdef MAP_NORESERVE
    flags |= MAP_NORESERVE;
#endif
    void* p = mmap(NULL, size, PROT_NONE, flags, -1, 0);
    if (p == MAP_FAILED) {
        return NULL;
    }
    return p;
}

int vx_mem_commit(void* ptr, size_t size) {
    if (ptr == NULL || size == 0) {
        return -1;
    }
    return mprotect(ptr, size, PROT_READ | PROT_WRITE);
}

// temporary btw
void vx_mem_unmap(void* ptr, size_t size) {
    if (ptr != NULL && size != 0) {
        munmap(ptr, size);
    }
}

// works dont ask
int vx_mem_make_exec(void* ptr, size_t size) {
    if (ptr == NULL || size == 0) {
        return -1;
    }
    return mprotect(ptr, size, PROT_READ | PROT_EXEC);
}

size_t vx_page_size(void) {
    static size_t cached = 0;
    if (cached == 0) {
        long n = sysconf(_SC_PAGESIZE);
        cached = n > 0 ? (size_t)n : 4096;
    }
    return cached;
}

void vx_clear_icache(void* ptr, size_t size) {
#if defined(__GNUC__) || defined(__clang__)
    __builtin___clear_cache((char*)ptr, (char*)ptr + size);
#else
    (void)ptr;
    (void)size;
#endif
}
// temporary btw
// this is fine ig
