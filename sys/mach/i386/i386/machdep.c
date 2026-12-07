#include <sys/machdep.h>
#include <sys/kmem.h>

extern unsigned int multiboot_magic;
extern void*	    multiboot_info;

extern char _kernel_stack;

struct multiboot_info {
	unsigned int flags;
	unsigned int mem_lower;
	unsigned int mem_upper;
};

#define MULTIBOOT_MAGIC 0x2BADB002

void machdep_init(void) {
	struct multiboot_info* info = (struct multiboot_info*)multiboot_info;
	void*		       end  = (void*)0x1000000;

	/* if multiboot magic is not present, it was probably not booted from multiboot bootloader */
	if(multiboot_magic == MULTIBOOT_MAGIC && info != NULL && (info->flags & 0x1)) {
		end = (void*)(0x100000 + (info->mem_upper << 10));
	}

	kmem_init(&_kernel_stack, end);
}
