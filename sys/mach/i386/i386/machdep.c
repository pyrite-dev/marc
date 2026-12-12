#include <sys/machdep.h>
#include <sys/kmem.h>
#include <sys/initrd.h>

extern unsigned int multiboot_magic;
extern void*	    multiboot_info;

extern char _kernel_stack;

unsigned int i386_phys_end;

struct multiboot_info {
	unsigned int flags;
	unsigned int mem_lower;
	unsigned int mem_upper;
	unsigned int boot_device;
	unsigned int cmdline;
	unsigned int mods_count;
	unsigned int mods_addr;
};

struct multiboot_module {
	unsigned int mod_start;
	unsigned int mod_end;
	unsigned int string;
	unsigned int reserved;
};

#define MULTIBOOT_MAGIC 0x2BADB002

void machdep_init(void) {
	struct multiboot_info* info  = (struct multiboot_info*)multiboot_info;
	void*		       start = &_kernel_stack;
	void*		       end   = (void*)0x1000000;

	i386_phys_end = (unsigned int)end;

	/* if multiboot magic is not present, it was probably not booted from multiboot bootloader */
	if(multiboot_magic == MULTIBOOT_MAGIC && info != NULL) {
		if(info->flags & 0x1) {
			end = (void*)(0x100000 + (info->mem_upper << 10));

			i386_phys_end = (unsigned int)end;
		}

		if(info->flags & 0x8 && info->mods_count > 0) {
			struct multiboot_module* mod = (struct multiboot_module*)info->mods_addr;
			void*			 ms  = (void*)mod->mod_start;
			void*			 me  = (void*)mod->mod_end;

			if(me > ms) {
				unsigned int s	= (unsigned int)start;
				unsigned int e	= (unsigned int)end;
				unsigned int hi = (unsigned int)me;
				unsigned int lo = (unsigned int)ms;

				if(hi < s) hi = s;
				if(hi > e) hi = e;
				if(lo > e) lo = e;
				if(lo < s) lo = s;

				if(hi < e && e - hi >= lo - s) {
					start	     = (void*)hi;
					initrd_start = ms;
					initrd_end   = me;
				} else if(lo > s) {
					end	     = (void*)lo;
					initrd_start = ms;
					initrd_end   = me;
				}
			}
		}
	}

	kmem_init(start, end);
}
