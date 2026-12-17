#include <stdlib.h>

libc_realloc_t libc_realloc = NULL;

#ifndef __KERNEL__
extern void _heap_init(void);
#endif

void* realloc(void* ptr, size_t size) {
#ifndef __KERNEL__
	if(libc_realloc == NULL) _heap_init();
#endif
	if(libc_realloc == NULL) return NULL;
	return libc_realloc(ptr, size);
}
