#include <stdlib.h>

libc_malloc_t libc_malloc = NULL;

#ifndef __KERNEL__
extern void _heap_init(void);
#endif

void* malloc(size_t size) {
#ifndef __KERNEL__
	if(libc_malloc == NULL) _heap_init();
#endif
	if(libc_malloc == NULL) return NULL;
	return libc_malloc(size);
}
