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

#define VM_PROT_READ	0x1
#define VM_PROT_WRITE	0x2
#define VM_PROT_EXEC	0x4
#define VM_PROT_NOCACHE 0x8 /* device memory */

#define VM_PAGE_DIRTY 0x1
#define VM_PAGE_WIRED 0x2

struct vm_page {
	struct vm_page* next;
	struct vm_page* all_next;
	struct vm_page* hash_next;
	paddr_t		pa;
	int		refcount;
	int		pin;
	int		flags;
	int		swap_extent; /* -1: none */
};

struct proc;
struct swap_backend;

#define VM_HALLOC_BASE	 0x40000000U
#define VM_HALLOC_TOP	 0x80000000U
#define VM_IMAGE_BASE	 0x10000000U
#define VM_STACK_TOP	 0x40000000U
#define VM_STACK_MAX	 (1024 * 1024)
#define VM_REGION_HALLOC 0
#define VM_REGION_IMAGE	 1
#define VM_REGION_STACK	 2
#define VM_REGION_MMAP	 3

struct vnode;
struct mmap_seg;
struct vm_file_seg {
	struct vnode* vnode;
	unsigned int  va;
	long	      off;
	size_t	      filesz;
};

struct vm_entry {
	int		     state; /* 0 none, 1 resident, 2 swapped, 3 busy, 4 file */
	int		     referenced;
	int		     cow;
	int		     clean_file;
	int		     dirty; /* swap extent copy is stale */
	struct vnode*	     file_vnode;
	long		     file_off;
	unsigned int	     pa;
	struct swap_backend* swap_be;
	long		     swap_off;
	struct vm_entry*     clock_next;
	struct vm_entry*     clock_prev;
	struct vm_region*    region;
	unsigned int	     va;
};

struct vm_region {
	struct vm_region* next;
	struct proc*	  owner;
	unsigned int	  va;
	size_t		  size;
	int		  npages;
	int		  kind;
	int		  prot;
	struct vnode*	  file_vnodes[8];
	int		  nfile_vnodes;
	struct vm_entry*  entries;
	unsigned int	  phys_base; /* device region, 0: none */
};

struct vm_freerva {
	struct vm_freerva* next;
	unsigned int	   va;
	size_t		   size;
};

struct vmspace {
	int		   paged;
	unsigned int	   bump;
	struct vm_region*  regions;
	struct vm_freerva* freevas;
};

__BEGIN_EXTERN_C__

#ifdef __KERNEL__
const char* vm_mode_name(void);

void* vm_phys_alloc_page(void);
void* vm_phys_alloc_page_pressure(void);
void  vm_phys_free_page(void* page);

int   vm_paged_proc(struct proc* proc);
int   vm_paged_possible(void);
int   vm_exec_setup(struct proc* proc, unsigned int* pages, size_t span, const struct vm_file_seg* segs, int nsegs);
int   vm_image_owned(struct proc* proc);
void* vm_halloc(struct proc* proc, size_t size);
int   vm_hfree(struct proc* proc, void* ptr);
void* vm_mmap(struct proc* proc, struct vnode* vnode, size_t span, const struct mmap_seg* segs, int nsegs);
void* vm_mmap_device(struct proc* proc, unsigned int phys, size_t span);
int   vm_munmap(struct proc* proc, void* ptr);
void  vm_space_free(struct proc* proc);
int   vm_fault(struct proc* proc, unsigned int va, int write);
int   vm_fault_range(struct proc* proc, const void* addr, size_t len, int write);
int   vm_pin_range(struct proc* proc, const void* addr, size_t len, int write);
int   vm_addr_mapped(struct proc* proc, const void* addr, size_t len);
void  vm_unpin_range(struct proc* proc, const void* addr, size_t len);
int   vm_fork(struct proc* parent, struct proc* child);
int   vm_pressure_relief(void);
void* vm_malloc_pressure(size_t size);
#endif

__END_EXTERN_C__

#endif
