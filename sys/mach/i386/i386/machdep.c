#include <sys/machdep.h>
#include <sys/kmem.h>

void machdep_init(void) {
	kmem_init(0, 0); /* TODO */
}
