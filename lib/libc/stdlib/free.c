#include <stdlib.h>

libc_free_t libc_free = NULL;

#ifndef __KERNEL__
extern void _heap_init(void);
#endif

void free(void* ptr) {
	if(ptr == NULL) return;
#ifndef __KERNEL__
	if(libc_free == NULL) _heap_init();
#endif
	if(libc_free != NULL) libc_free(ptr);
}
