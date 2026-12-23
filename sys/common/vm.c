#include <sys/vm.h>
#include <sys/spinlock.h>

#include <machine/pmap.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

const char* vm_mode_name(void) {
#if VM_PAGED_POSSIBLE
	return pmap_mmu_present() ? "paged" : "flat (no MMU)";
#else
	return "flat (legacy)";
#endif
}

#if VM_PAGED_POSSIBLE

#define VM_CHUNK_PAGES 32

static spinlock_t      vm_lock;
static struct vm_page* vm_free_list;
static struct vm_page* vm_all_pages;
static int	       vm_lock_ready;

static int vm_grow(void) {
	struct vm_page* pages;
	unsigned int	raw;
	unsigned int	base;
	int		i;

	raw = (unsigned int)malloc(VM_CHUNK_PAGES * VM_PAGE_SIZE + VM_PAGE_SIZE);
	if(raw == 0) return -1;

	pages = malloc(sizeof(*pages) * VM_CHUNK_PAGES);
	if(pages == NULL) {
		free((void*)raw);
		return -1;
	}

	base = (raw + VM_PAGE_MASK) & ~VM_PAGE_MASK;

	for(i = 0; i < VM_CHUNK_PAGES; i++) {
		pages[i].pa	     = base + i * VM_PAGE_SIZE;
		pages[i].refcount    = 0;
		pages[i].flags	     = 0;
		pages[i].swap_extent = -1;
		pages[i].next	     = vm_free_list;
		vm_free_list	     = &pages[i];
		pages[i].all_next    = vm_all_pages;
		vm_all_pages	     = &pages[i];
	}

	return 0;
}

void* vm_phys_alloc_page(void) {
	struct vm_page* page;
	intr_flags_t	flags;

	if(!vm_lock_ready) {
		spinlock_init(&vm_lock);
		vm_lock_ready = 1;
	}

	flags = spinlock_lock_irqsave(&vm_lock);

	if(vm_free_list == NULL && vm_grow() != 0) {
		spinlock_unlock_irqrestore(&vm_lock, flags);
		return NULL;
	}

	page	      = vm_free_list;
	vm_free_list  = page->next;
	page->next    = NULL;
	page->refcount = 1;
	page->flags   = 0;

	spinlock_unlock_irqrestore(&vm_lock, flags);

	memset((void*)page->pa, 0, VM_PAGE_SIZE);

	return (void*)page->pa;
}

void vm_phys_free_page(void* addr) {
	struct vm_page* page;
	intr_flags_t	flags;
	unsigned int	pa = (unsigned int)addr & ~VM_PAGE_MASK;

	if(addr == NULL) return;

	if(!vm_lock_ready) return;

	flags = spinlock_lock_irqsave(&vm_lock);

	for(page = vm_all_pages; page != NULL; page = page->all_next) {
		if(page->pa == pa) break;
	}

	if(page == NULL || page->refcount <= 0) {
		spinlock_unlock_irqrestore(&vm_lock, flags);
		return;
	}

	if(--page->refcount > 0) {
		spinlock_unlock_irqrestore(&vm_lock, flags);
		return;
	}

	page->flags	= 0;
	page->swap_extent = -1;
	page->next	= vm_free_list;
	vm_free_list	= page;

	spinlock_unlock_irqrestore(&vm_lock, flags);
}

#else

void* vm_phys_alloc_page(void) {
	return NULL;
}

void vm_phys_free_page(void* page) {
	(void)page;
}

#endif
