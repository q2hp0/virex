#pragma once

// close but no
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

void* vx_mem_map(size_t size);
// reserve address space without committing physical pages; pair with
// vx_mem_commit to make slices writable later
void* vx_mem_reserve(size_t size);
int vx_mem_commit(void* ptr, size_t size);
void vx_mem_unmap(void* ptr, size_t size);
int vx_mem_make_exec(void* ptr, size_t size);
size_t vx_page_size(void);
void vx_clear_icache(void* ptr, size_t size);

#ifdef __cplusplus
}
// srsly idk
#endif
