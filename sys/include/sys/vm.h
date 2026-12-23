#ifndef __SYS_VM_H__
#define __SYS_VM_H__

#include <sys/cdefs.h>
#include <sys/types.h>

#ifdef VM
#define VM_PAGED_POSSIBLE 1
#else
#define VM_PAGED_POSSIBLE 0
#endif

#if VM_PAGED_POSSIBLE && !defined(__i386__) && !defined(__m68k__)
#error "options VM: no paged implementation for this architecture"
#endif

#define VM_PAGE_SHIFT 12
#define VM_PAGE_SIZE  (1U << VM_PAGE_SHIFT)
#define VM_PAGE_MASK  (VM_PAGE_SIZE - 1)

#define VM_PROT_READ  0x1
#define VM_PROT_WRITE 0x2
#define VM_PROT_EXEC  0x4

#define VM_PAGE_DIRTY 0x1
#define VM_PAGE_WIRED 0x2

struct vm_page {
	struct vm_page* next;
	struct vm_page* all_next;
	paddr_t		pa;
	int		refcount;
	int		flags;
	int		swap_extent; /* -1: none */
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
const char* vm_mode_name(void);

void* vm_phys_alloc_page(void);
void  vm_phys_free_page(void* page);
#endif

__END_EXTERN_C__

#endif
