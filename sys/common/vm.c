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

#define VM_CHUNK_PAGES 8

static spinlock_t      vm_lock;
static struct vm_page* vm_free_list;
static struct vm_page* vm_all_pages;
#define VM_PAGE_HASH_SIZE 1024
static struct vm_page* vm_page_hash[VM_PAGE_HASH_SIZE];

static struct vm_page* vm_phys_lookup(unsigned int pa) {
	struct vm_page* page;

	pa &= ~VM_PAGE_MASK;
	for(page = vm_page_hash[(pa >> VM_PAGE_SHIFT) & (VM_PAGE_HASH_SIZE - 1)]; page != NULL; page = page->hash_next) {
		if(page->pa == pa) return page;
	}
	return NULL;
}
static int vm_lock_ready;

struct vm_chunk {
	struct vm_chunk* next;
	unsigned int	 raw;
	struct vm_page*	 pages;
};
static struct vm_chunk* vm_chunks;

static int vm_grow(void) {
	struct vm_page*	 pages;
	struct vm_chunk* chunk;
	unsigned int	 raw;
	unsigned int	 base;
	intr_flags_t	 flags;
	int		 i;

	raw = (unsigned int)malloc(VM_CHUNK_PAGES * VM_PAGE_SIZE + VM_PAGE_SIZE);
	if(raw == 0) return -1;

	pages = malloc(sizeof(*pages) * VM_CHUNK_PAGES);
	chunk = malloc(sizeof(*chunk));
	if(pages == NULL || chunk == NULL) {
		free(pages);
		free(chunk);
		free((void*)raw);
		return -1;
	}
	chunk->raw   = raw;
	chunk->pages = pages;

	flags	    = spinlock_lock_irqsave(&vm_lock);
	chunk->next = vm_chunks;
	vm_chunks   = chunk;

	base = (raw + VM_PAGE_MASK) & ~VM_PAGE_MASK;

	for(i = 0; i < VM_CHUNK_PAGES; i++) {
		pages[i].pa							       = base + i * VM_PAGE_SIZE;
		pages[i].refcount						       = 0;
		pages[i].pin							       = 0;
		pages[i].flags							       = 0;
		pages[i].swap_extent						       = -1;
		pages[i].next							       = vm_free_list;
		vm_free_list							       = &pages[i];
		pages[i].all_next						       = vm_all_pages;
		vm_all_pages							       = &pages[i];
		pages[i].hash_next						       = vm_page_hash[(pages[i].pa >> VM_PAGE_SHIFT) & (VM_PAGE_HASH_SIZE - 1)];
		vm_page_hash[(pages[i].pa >> VM_PAGE_SHIFT) & (VM_PAGE_HASH_SIZE - 1)] = &pages[i];
	}
	spinlock_unlock_irqrestore(&vm_lock, flags);
	return 0;
}

void* vm_phys_alloc_page(void) {
	struct vm_page* page;
	intr_flags_t	flags;

	if(!vm_lock_ready) {
		spinlock_init(&vm_lock);
		vm_lock_ready = 1;
	}

	for(;;) {
		flags = spinlock_lock_irqsave(&vm_lock);
		if(vm_free_list != NULL) break;
		spinlock_unlock_irqrestore(&vm_lock, flags);
		if(vm_grow() != 0) return NULL;
	}

	page	       = vm_free_list;
	vm_free_list   = page->next;
	page->next     = NULL;
	page->refcount = 1;
	page->pin      = 0;
	page->flags    = 0;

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

	page = vm_phys_lookup(pa);

	if(page == NULL || page->refcount <= 0) {
		spinlock_unlock_irqrestore(&vm_lock, flags);
		return;
	}

	if(--page->refcount > 0) {
		spinlock_unlock_irqrestore(&vm_lock, flags);
		return;
	}

	page->flags	  = 0;
	page->swap_extent = -1;
	page->next	  = vm_free_list;
	vm_free_list	  = page;

	spinlock_unlock_irqrestore(&vm_lock, flags);
}

int vm_phys_ref(unsigned int pa) {
	struct vm_page* page;
	intr_flags_t	flags;
	int		n = -1;

	if(!vm_lock_ready) return -1;
	flags = spinlock_lock_irqsave(&vm_lock);
	page  = vm_phys_lookup(pa);
	if(page != NULL) n = ++page->refcount;
	spinlock_unlock_irqrestore(&vm_lock, flags);
	return n;
}

int vm_phys_refcount(unsigned int pa) {
	struct vm_page* page;
	intr_flags_t	flags;
	int		n = 0;

	if(!vm_lock_ready) return 0;
	flags = spinlock_lock_irqsave(&vm_lock);
	page  = vm_phys_lookup(pa);
	if(page != NULL) n = page->refcount;
	spinlock_unlock_irqrestore(&vm_lock, flags);
	return n;
}

static struct vm_page* vm_phys_find(unsigned int pa) {
	return vm_phys_lookup(pa);
}

void vm_phys_pin(unsigned int pa) {
	struct vm_page* page;
	intr_flags_t	flags;

	if(!vm_lock_ready) return;
	flags = spinlock_lock_irqsave(&vm_lock);
	page  = vm_phys_find(pa);
	if(page != NULL) page->pin++;
	spinlock_unlock_irqrestore(&vm_lock, flags);
}

void vm_phys_unpin(unsigned int pa) {
	struct vm_page* page;
	intr_flags_t	flags;

	if(!vm_lock_ready) return;
	flags = spinlock_lock_irqsave(&vm_lock);
	page  = vm_phys_find(pa);
	if(page != NULL && page->pin > 0) page->pin--;
	spinlock_unlock_irqrestore(&vm_lock, flags);
}

static int vm_phys_pinned(unsigned int pa) {
	struct vm_page* page;
	intr_flags_t	flags;
	int		n = 0;

	if(!vm_lock_ready) return 0;
	flags = spinlock_lock_irqsave(&vm_lock);
	page  = vm_phys_find(pa);
	if(page != NULL) n = page->pin;
	spinlock_unlock_irqrestore(&vm_lock, flags);
	return n;
}

int vm_reclaim_chunks(void) {
	struct vm_chunk** link;
	int		  freed = 0;
	intr_flags_t	  flags;

	if(!vm_lock_ready) return 0;
	flags = spinlock_lock_irqsave(&vm_lock);
	for(link = &vm_chunks; *link != NULL;) {
		struct vm_chunk* chunk = *link;
		int		 i;

		for(i = 0; i < VM_CHUNK_PAGES; i++) {
			if(chunk->pages[i].refcount > 0 || chunk->pages[i].pin > 0) break;
		}
		if(i < VM_CHUNK_PAGES) {
			link = &chunk->next;
			continue;
		}
		for(i = 0; i < VM_CHUNK_PAGES; i++) {
			struct vm_page** scan;

			for(scan = &vm_free_list; *scan != NULL; scan = &(*scan)->next) {
				if(*scan == &chunk->pages[i]) {
					*scan = (*scan)->next;
					break;
				}
			}
			for(scan = &vm_all_pages; *scan != NULL; scan = &(*scan)->all_next) {
				if(*scan == &chunk->pages[i]) {
					*scan = (*scan)->all_next;
					break;
				}
			}
			for(scan		= &vm_page_hash[(chunk->pages[i].pa >> VM_PAGE_SHIFT) & (VM_PAGE_HASH_SIZE - 1)];
			    *scan != NULL; scan = &(*scan)->hash_next) {
				if(*scan == &chunk->pages[i]) {
					*scan = (*scan)->hash_next;
					break;
				}
			}
		}
		*link = chunk->next;
		free(chunk->pages);
		free((void*)chunk->raw);
		free(chunk);
		freed++;
	}
	spinlock_unlock_irqrestore(&vm_lock, flags);
	return freed;
}

#else

void* vm_phys_alloc_page(void) {
	return NULL;
}

void vm_phys_free_page(void* page) {
	(void)page;
}

void* vm_phys_alloc_page_pressure(void) {
	return NULL;
}

#endif

#include <sys/proc.h>
#include <sys/swap.h>
#include <sys/vfs.h>
#include <sys/uio.h>
#include <sys/mman.h>
#include <sys/waiter.h>
#include <sys/thread.h>
#include <sys/sched.h>
#include <sys/interrupt.h>

#if VM_PAGED_POSSIBLE

static spinlock_t	vm_clock_lock;
static struct vm_entry* vm_clock_hand;
static int		vm_clock_ready;
static waiter_t		vm_busy_wait;
static spinlock_t	vm_relief_lock;
static waiter_t		vm_relief_wait;
static thread_t*	vm_relief_owner;
static unsigned long	vm_stat_faults;
static unsigned long	vm_stat_evicts;

struct vm_file_cache {
	struct vm_file_cache* next;
	struct vm_file_cache* prev;
	struct vm_file_cache* hash_next;
	struct vnode*	      vnode;
	long		      off;
	unsigned int	      pa;
};
static struct vm_file_cache* vm_file_cache;
#define VM_FILE_CACHE_HASH_SIZE 256
static struct vm_file_cache* vm_file_cache_hash[VM_FILE_CACHE_HASH_SIZE];
static struct vm_file_cache* vm_file_cache_drop_cursor;

static struct vm_file_cache** vm_file_cache_bucket(struct vnode* vnode, long off) {
	unsigned int h = ((unsigned int)vnode >> 4) ^ ((unsigned int)off >> VM_PAGE_SHIFT);
	return &vm_file_cache_hash[h & (VM_FILE_CACHE_HASH_SIZE - 1)];
}

static unsigned int vm_file_cache_lookup(struct vnode* vnode, long off) {
	struct vm_file_cache* c;
	for(c = *vm_file_cache_bucket(vnode, off); c != NULL; c = c->hash_next) {
		if(c->vnode == vnode && c->off == off) return c->pa;
	}
	return 0;
}

static unsigned int vm_file_cache_lookup_ref(struct vnode* vnode, long off) {
	unsigned int pa;

	sched_preempt_disable();
	pa = vm_file_cache_lookup(vnode, off);
	if(pa != 0 && vm_phys_ref(pa) < 0) pa = 0;
	sched_preempt_enable();
	return pa;
}

static void vm_file_cache_add(struct vnode* vnode, long off, unsigned int pa) {
	struct vm_file_cache* c;
	if(vm_file_cache_lookup(vnode, off) != 0) return;
	c = malloc(sizeof(*c));
	if(c == NULL) return;
	c->vnode = vnode;
	vnode_get(vnode);
	c->off = off;
	c->pa  = pa;
	if(vm_phys_ref(pa) < 0) {
		vnode_put(vnode);
		free(c);
		return;
	}
	c->next = vm_file_cache;
	c->prev = NULL;
	if(vm_file_cache != NULL) vm_file_cache->prev = c;
	vm_file_cache			  = c;
	c->hash_next			  = *vm_file_cache_bucket(vnode, off);
	*vm_file_cache_bucket(vnode, off) = c;
}

static int vm_file_cache_drop(void) {
	struct vm_file_cache* c;
	int		      scanned = 0;

	if(vm_file_cache == NULL) return -1;
	if(vm_file_cache_drop_cursor == NULL) vm_file_cache_drop_cursor = vm_file_cache;
	c = vm_file_cache_drop_cursor;
	while(c != NULL && scanned < 64) {
		struct vm_file_cache* next = c->next;
		scanned++;
		if(vm_phys_refcount(c->pa) <= 1 && !vm_phys_pinned(c->pa)) {
			struct vm_file_cache** hlink;
			vm_file_cache_drop_cursor = next;
			if(c->prev != NULL) c->prev->next = next;
			else
				vm_file_cache = next;
			if(next != NULL) next->prev = c->prev;
			for(hlink = vm_file_cache_bucket(c->vnode, c->off); *hlink != NULL; hlink = &(*hlink)->hash_next) {
				if(*hlink == c) {
					*hlink = c->hash_next;
					break;
				}
			}
			vm_phys_free_page((void*)c->pa);
			vnode_put(c->vnode);
			free(c);
			return 0;
		}
		c = next;
	}
	vm_file_cache_drop_cursor = c;
	return -1;
}

static void vm_clock_init(void) {
	if(!vm_clock_ready) {
		spinlock_init(&vm_clock_lock);
		waiter_init(&vm_busy_wait);
		spinlock_init(&vm_relief_lock);
		waiter_init(&vm_relief_wait);
		vm_clock_ready = 1;
	}
}

static void vm_entry_wait(struct vm_entry* entry) {
	intr_flags_t flags;
	thread_t*    thread  = thread_current();
	int	     preempt = 0;

	vm_clock_init();
	flags = spinlock_lock_irqsave(&vm_clock_lock);
	if(entry->state == 3) {
		if(thread != NULL) {
			preempt		= thread->preempt;
			thread->preempt = 0;
		}
		waiter_sleep(&vm_busy_wait, &vm_clock_lock, flags);
		if(thread != NULL) thread->preempt = preempt;
	}
	spinlock_unlock_irqrestore(&vm_clock_lock, flags);
}

static void vm_entry_wake(void) {
	intr_flags_t flags;

	vm_clock_init();
	flags = spinlock_lock_irqsave(&vm_clock_lock);
	spinlock_unlock_irqrestore(&vm_clock_lock, flags);
	waiter_wakeup(&vm_busy_wait);
}

int vm_paged_possible(void) {
#if defined(__i386__) || defined(__m68k__)
	return pmap_mmu_present();
#else
	return 0;
#endif
}

int vm_paged_proc(struct proc* proc) {
	if(proc == NULL) return 0;
	if(!pmap_mmu_present()) return 0;
	if(proc->pmap == NULL || proc->pmap == pmap_kernel()) return 0;
	return 1;
}

static struct vmspace* vm_space(struct proc* proc) {
	if(proc->vmspace == NULL) {
		proc->vmspace = vm_malloc_pressure(sizeof(*proc->vmspace));
		if(proc->vmspace == NULL) return NULL;
		memset(proc->vmspace, 0, sizeof(*proc->vmspace));
		proc->vmspace->paged = 1;
		proc->vmspace->bump  = VM_HALLOC_BASE;
	}
	return proc->vmspace;
}

static struct proc* vm_owner(struct proc* proc) {
	if(proc != NULL && proc->vmspace == NULL && proc->vfork && proc->parent != NULL) return proc->parent;
	return proc;
}

static struct vm_region* vm_region_alloc(struct proc* proc, size_t size, int kind) {
	struct vmspace*	    vs;
	struct vm_region*   region;
	struct vm_freerva** link;
	size_t		    granted;
	int		    i;

	proc = vm_owner(proc);
	if(!vm_paged_proc(proc) || size == 0) return NULL;
	vs = vm_space(proc);
	if(vs == NULL) return NULL;

	granted = (size + VM_PAGE_MASK) & ~(size_t)VM_PAGE_MASK;

	region = vm_malloc_pressure(sizeof(*region));
	if(region == NULL) return NULL;
	memset(region, 0, sizeof(*region));
	region->npages	= (int)(granted / VM_PAGE_SIZE);
	region->entries = vm_malloc_pressure(sizeof(*region->entries) * region->npages);
	if(region->entries == NULL) {
		free(region);
		return NULL;
	}
	memset(region->entries, 0, sizeof(*region->entries) * region->npages);

	region->va = 0;
	for(link = &vs->freevas; *link != NULL; link = &(*link)->next) {
		if((*link)->size >= granted) {
			struct vm_freerva* fv = *link;
			region->va	      = fv->va;
			*link		      = fv->next;
			if(fv->size > granted) {
				fv->va += (unsigned int)granted;
				fv->size -= granted;
				fv->next    = vs->freevas;
				vs->freevas = fv;
			} else {
				free(fv);
			}
			break;
		}
	}
	if(region->va == 0) {
		if(vs->bump + granted < vs->bump || vs->bump + granted > VM_HALLOC_TOP) {
			free(region->entries);
			free(region);
			return NULL;
		}
		region->va = vs->bump;
		vs->bump += (unsigned int)granted;
	}

	region->owner = proc;
	region->kind  = kind;
	region->size  = granted;
	for(i = 0; i < region->npages; i++) {
		region->entries[i].region   = region;
		region->entries[i].va	    = region->va + i * VM_PAGE_SIZE;
		region->entries[i].swap_off = -1;
	}
	region->next = vs->regions;
	vs->regions  = region;

	return region;
}

void* vm_halloc(struct proc* proc, size_t size) {
	struct vm_region* region = vm_region_alloc(proc, size, VM_REGION_HALLOC);

	return region != NULL ? (void*)(unsigned int)region->va : NULL;
}

static void vm_clock_remove(struct vm_entry* entry) {
	intr_flags_t flags;

	vm_clock_init();
	flags = spinlock_lock_irqsave(&vm_clock_lock);
	if(entry->clock_next != NULL) {
		if(vm_clock_hand == entry) {
			vm_clock_hand = entry->clock_next == entry ? NULL : entry->clock_next;
		}
		entry->clock_prev->clock_next = entry->clock_next;
		entry->clock_next->clock_prev = entry->clock_prev;
		entry->clock_next	      = NULL;
		entry->clock_prev	      = NULL;
	}
	spinlock_unlock_irqrestore(&vm_clock_lock, flags);
}

static void vm_clock_add(struct vm_entry* entry) {
	intr_flags_t flags;

	vm_clock_init();
	flags = spinlock_lock_irqsave(&vm_clock_lock);
	if(vm_clock_hand == NULL) {
		entry->clock_next = entry;
		entry->clock_prev = entry;
		vm_clock_hand	  = entry;
	} else {
		entry->clock_next	      = vm_clock_hand->clock_next;
		entry->clock_prev	      = vm_clock_hand;
		entry->clock_next->clock_prev = entry;
		vm_clock_hand->clock_next     = entry;
	}
	spinlock_unlock_irqrestore(&vm_clock_lock, flags);
}

static void vm_entry_release(struct vm_entry* entry) {
	for(;;) {
		while(entry->state == 3) vm_entry_wait(entry);
		sched_preempt_disable();
		if(entry->state != 3) break;
		sched_preempt_enable();
	}
	if(entry->state == 1) {
		vm_clock_remove(entry);
		pmap_remove(entry->region->owner->pmap, entry->va);
		vm_phys_free_page((void*)entry->pa);
	} else if(entry->state == 5) {
		pmap_remove(entry->region->owner->pmap, entry->va);
	}
	if(entry->swap_be != NULL) {
		swap_extent_free(entry->swap_be, entry->swap_off, VM_PAGE_SIZE);
		entry->swap_be	= NULL;
		entry->swap_off = -1;
	}
	entry->state = 0;
	entry->pa    = 0;
	sched_preempt_enable();
}

static void vm_region_free(struct vm_region* region, int keep_va) {
	struct vmspace* vs = region->owner->vmspace;
	int		i;

	for(i = 0; i < region->npages; i++) vm_entry_release(&region->entries[i]);
	for(i = 0; i < region->nfile_vnodes; i++) vnode_put(region->file_vnodes[i]);
	if(keep_va && vs != NULL) {
		struct vm_freerva* fv = malloc(sizeof(*fv));
		if(fv != NULL) {
			fv->va	    = region->va;
			fv->size    = region->size;
			fv->next    = vs->freevas;
			vs->freevas = fv;
		}
	}
	free(region->entries);
	free(region);
}

static int vm_region_unmap(struct proc* proc, void* ptr, int kind) {
	struct vm_region** link;

	proc = vm_owner(proc);
	if(proc == NULL || proc->vmspace == NULL) return 0;
	for(link = &proc->vmspace->regions; *link != NULL; link = &(*link)->next) {
		if((*link)->kind == kind && (*link)->va == (unsigned int)ptr) {
			struct vm_region* region = *link;
			*link			 = region->next;
			vm_region_free(region, 1);
			return 1;
		}
	}
	return 0;
}

int vm_hfree(struct proc* proc, void* ptr) {
	return vm_region_unmap(proc, ptr, VM_REGION_HALLOC);
}

int vm_munmap(struct proc* proc, void* ptr) {
	return vm_region_unmap(proc, ptr, VM_REGION_MMAP);
}

void vm_space_free(struct proc* proc) {
	struct vmspace* vs;

	if(proc == NULL || proc->vmspace == NULL) return;
	vs = proc->vmspace;
	while(vs->regions != NULL) {
		struct vm_region* region = vs->regions;
		vs->regions		 = region->next;
		vm_region_free(region, 0);
	}
	while(vs->freevas != NULL) {
		struct vm_freerva* fv = vs->freevas;
		vs->freevas	      = fv->next;
		free(fv);
	}
	vs->bump = VM_HALLOC_BASE;
}

static int vm_evict_one(void) {
	struct vm_entry* victim = NULL;
	intr_flags_t	 flags;
	int		 pass;

	vm_clock_init();

	flags = spinlock_lock_irqsave(&vm_clock_lock);
	for(pass = 0; pass < 2 && victim == NULL; pass++) {
		struct vm_entry* start	 = vm_clock_hand;
		struct vm_entry* scan	 = start;
		struct vm_entry* dirty	 = NULL;
		int		 scanned = 0;
		struct proc*	 current = proc_current();
		if(scan == NULL) break;
		do {
			struct vm_entry* next = scan->clock_next;
			if(scan->state == 1 && !vm_phys_pinned(scan->pa)) {
				if(pmap_clear_referenced(scan->region->owner->pmap, scan->va)) scan->referenced = 1;
				if(scan->referenced) {
					scan->referenced = 0;
				} else if(scan->clean_file || (scan->swap_be != NULL && !scan->dirty)) {
					victim	      = scan;
					vm_clock_hand = next == scan ? NULL : next;
					break;
				} else if(dirty == NULL || (dirty->region->owner == current && scan->region->owner != current)) {
					dirty = scan;
				}
			}
			scan = next;
			scanned++;
			if(dirty != NULL && dirty->region->owner != current && scanned >= 64) break;
		} while(scan != start);
		if(victim == NULL && dirty != NULL && (pass == 1 || (scanned >= 64 && dirty->region->owner != current))) {
			victim	      = dirty;
			vm_clock_hand = dirty->clock_next == dirty ? NULL : dirty->clock_next;
		}
	}
	if(victim != NULL) {
		victim->clock_prev->clock_next = victim->clock_next;
		victim->clock_next->clock_prev = victim->clock_prev;
		victim->clock_next	       = NULL;
		victim->clock_prev	       = NULL;
		victim->state		       = 3;
	}
	spinlock_unlock_irqrestore(&vm_clock_lock, flags);

	if(victim == NULL) return -1;

	if(victim->clean_file || (victim->swap_be != NULL && !victim->dirty)) {
		unsigned int pa = victim->pa;
		pmap_remove(victim->region->owner->pmap, victim->va);
		victim->pa    = 0;
		victim->cow   = 0;
		victim->state = victim->clean_file ? 4 : 2;
		vm_entry_wake();
		vm_phys_free_page((void*)pa);
		vm_stat_evicts++;
		return 0;
	}

	{
		struct swap_backend* be;
		long		     off;
		unsigned int	     pa = victim->pa;

		vm_phys_pin(pa);
		pmap_protect(victim->region->owner->pmap, victim->va, VM_PROT_READ);
		if(swap_extent_alloc(VM_PAGE_SIZE, &be, &off) != 0 ||
		   swap_extent_write(be, off, (void*)pa, VM_PAGE_SIZE) != 0) {
			vm_phys_unpin(pa);
			if(!victim->cow && !victim->clean_file)
				pmap_protect(victim->region->owner->pmap, victim->va,
					     VM_PROT_READ | VM_PROT_WRITE);
			victim->referenced = 1;
			vm_clock_add(victim);
			victim->state = 1;
			vm_entry_wake();
			return -1;
		}
		pmap_remove(victim->region->owner->pmap, victim->va);
		if(victim->swap_be != NULL) swap_extent_free(victim->swap_be, victim->swap_off, VM_PAGE_SIZE);
		victim->swap_be	 = be;
		victim->swap_off = off;
		victim->dirty	 = 0;
		victim->pa	 = 0;
		victim->cow	 = 0;
		victim->state	 = 2;
		vm_entry_wake();
		vm_phys_unpin(pa);
		vm_phys_free_page((void*)pa);
		vm_stat_evicts++;
		swap_stat_evict(VM_PAGE_SIZE);
	}
	return 0;
}

int vm_pressure_relief(void) {
	thread_t*    thread = thread_current();
	intr_flags_t flags;
	int	     progress = 0;
	int	     i;

	if(thread == NULL || thread->preempt != 0 || intr_nesting != 0) return 0;
	vm_clock_init();

	flags = spinlock_lock_irqsave(&vm_relief_lock);
	while(vm_relief_owner != NULL && vm_relief_owner != thread) {
		waiter_sleep(&vm_relief_wait, &vm_relief_lock, flags);
	}
	if(vm_relief_owner == thread) {
		spinlock_unlock_irqrestore(&vm_relief_lock, flags);
		return 0;
	}
	vm_relief_owner = thread;
	spinlock_unlock_irqrestore(&vm_relief_lock, flags);

	for(i = 0; i < 4; i++) {
		if(vm_file_cache_drop() == 0) progress = 1;
		else if(vm_evict_one() == 0)
			progress = 1;
		else
			break;
		if(vm_reclaim_chunks() > 0) {
			progress = 1;
			break;
		}
	}
	flags		= spinlock_lock_irqsave(&vm_relief_lock);
	vm_relief_owner = NULL;
	spinlock_unlock_irqrestore(&vm_relief_lock, flags);
	waiter_wakeup(&vm_relief_wait);
	return progress;
}

void* vm_malloc_pressure(size_t size) {
	void* ptr = malloc(size);

	while(ptr == NULL && intr_nesting == 0 && thread_current() != NULL &&
	      thread_current()->preempt == 0 && vm_pressure_relief()) ptr = malloc(size);
	return ptr;
}

static void* vm_page_alloc_evict(void) {
	void* page = vm_phys_alloc_page();
	while(page == NULL && (vm_file_cache_drop() == 0 || vm_evict_one() == 0)) page = vm_phys_alloc_page();
	return page;
}

void* vm_phys_alloc_page_pressure(void) {
	return vm_page_alloc_evict();
}

static int vm_file_read(struct vnode* vnode, long off, void* page) {
	struct iovec iov;
	struct uio   uio;
	int	     error;

	iov.iov_base = page;
	iov.iov_len  = VM_PAGE_SIZE;
	error	     = uio_init(&uio, &iov, 1, (off_t)off, UIO_READ, UIO_SYSSPACE);
	if(error != 0) return -1;
	error = vnode->ops->read(vnode, &uio);
	if(error != 0) return -1;
	if(uio.uio_resid != 0) memset((char*)page + VM_PAGE_SIZE - uio.uio_resid, 0, uio.uio_resid);
	return 0;
}

static int vm_file_read_range(struct vnode* vnode, long off, void* buf, size_t len) {
	struct iovec iov;
	struct uio   uio;

	iov.iov_base = buf;
	iov.iov_len  = len;
	if(uio_init(&uio, &iov, 1, (off_t)off, UIO_READ, UIO_SYSSPACE) != 0) return -1;
	if(vnode->ops->read(vnode, &uio) != 0) return -1;
	return uio.uio_resid == 0 ? 0 : -1;
}

void* vm_mmap(struct proc* proc, struct vnode* vnode, size_t span, const struct mmap_seg* segs, int nsegs) {
	struct vm_region* region;
	int		  i;
	int		  j;

	if(!vm_paged_proc(proc) || vnode == NULL || span == 0) return NULL;
	if(nsegs <= 0 || nsegs > MMAP_MAX_SEGS) return NULL;
	for(i = 0; i < nsegs; i++) {
		if(segs[i].filesz > segs[i].memsz) return NULL;
		if(segs[i].vaddr + segs[i].memsz < segs[i].vaddr) return NULL;
		if(segs[i].vaddr + segs[i].memsz > span) return NULL;
		if(segs[i].offset + segs[i].filesz < segs[i].offset) return NULL;
		for(j = i + 1; j < nsegs; j++) {
			if(segs[i].vaddr < segs[j].vaddr + segs[j].memsz &&
			   segs[j].vaddr < segs[i].vaddr + segs[i].memsz) return NULL;
		}
	}

	region = vm_region_alloc(proc, span, VM_REGION_MMAP);
	if(region == NULL) return NULL;
	region->file_vnodes[0] = vnode;
	vnode_get(vnode);
	region->nfile_vnodes = 1;

	for(i = 0; i < region->npages; i++) {
		struct vm_entry* entry = &region->entries[i];
		unsigned int	 rel   = (unsigned int)i * VM_PAGE_SIZE;

		for(j = 0; j < nsegs; j++) {
			unsigned int start;
			unsigned int end;
			void*	     page;

			if(segs[j].filesz == 0) continue;
			start = segs[j].vaddr > rel ? segs[j].vaddr : rel;
			end   = segs[j].vaddr + segs[j].filesz;
			if(end > rel + VM_PAGE_SIZE) end = rel + VM_PAGE_SIZE;
			if(start >= end) continue;

			if(start == rel && end == rel + VM_PAGE_SIZE &&
			   (segs[j].vaddr & VM_PAGE_MASK) == (segs[j].offset & VM_PAGE_MASK)) {
				entry->clean_file = 1;
				entry->file_vnode = vnode;
				entry->file_off	  = (long)segs[j].offset + (long)(rel - segs[j].vaddr);
				entry->state	  = 4;
				break;
			}
			if(entry->state == 1) {
				page = (void*)entry->pa;
			} else {
				page = vm_page_alloc_evict();
				if(page == NULL) goto fail;
			}
			if(vm_file_read_range(vnode, (long)segs[j].offset + (long)(start - segs[j].vaddr),
					      (char*)page + (start - rel), end - start) != 0) {
				if(entry->state != 1) vm_phys_free_page(page);
				goto fail;
			}
			if(entry->state == 1) continue;
			if(pmap_enter(proc->pmap, entry->va, (unsigned int)page,
				      VM_PROT_READ | VM_PROT_WRITE) != 0) {
				vm_phys_free_page(page);
				goto fail;
			}
			entry->pa	  = (unsigned int)page;
			entry->state	  = 1;
			entry->referenced = 1;
			vm_clock_add(entry);
		}
	}
	return (void*)(unsigned int)region->va;
fail:
	vm_region_unmap(proc, (void*)(unsigned int)region->va, VM_REGION_MMAP);
	return NULL;
}

void* vm_mmap_device(struct proc* proc, unsigned int phys, size_t span) {
	struct vm_region* region;

	if(!vm_paged_proc(proc) || phys == 0 || span == 0) return NULL;
	if((phys & VM_PAGE_MASK) != 0) return NULL;
	region = vm_region_alloc(proc, span, VM_REGION_MMAP);
	if(region == NULL) return NULL;
	region->phys_base = phys;
	return (void*)region->va;
}

int vm_fault(struct proc* proc, unsigned int va, int write) {
	struct vm_region* region;
	struct vm_entry*  entry;
	void*		  page;
	int		  oldstate;

	proc = vm_owner(proc);
	if(!vm_paged_proc(proc) || proc->vmspace == NULL) return -1;
	va &= ~VM_PAGE_MASK;

	for(;;) {
		sched_preempt_disable();
		for(region = proc->vmspace->regions; region != NULL; region = region->next) {
			if(va >= region->va && va < region->va + region->size) break;
		}
		if(region == NULL) {
			sched_preempt_enable();
			return -1;
		}
		entry = &region->entries[(va - region->va) / VM_PAGE_SIZE];
		if(entry->state != 3) break;
		sched_preempt_enable();
		vm_entry_wait(entry);
	}
	if(region->kind == VM_REGION_STACK) {
		unsigned int limit = VM_STACK_MAX;
		rlim_t	     cur   = proc->rlimit[RLIMIT_STACK].rlim_cur;
		if(cur != RLIM_INFINITY && cur >= 0 && (unsigned long)cur < limit) limit = (unsigned int)cur;
		if(limit < 32 * 1024) limit = 32 * 1024;
		if(va < VM_STACK_TOP - limit) {
			sched_preempt_enable();
			return -1;
		}
	}

	if(region->phys_base != 0) {
		if(entry->state == 5) {
			sched_preempt_enable();
			return 0;
		}
		entry->pa = region->phys_base + (va - region->va);
		if(pmap_enter(proc->pmap, va, entry->pa, VM_PROT_READ | VM_PROT_WRITE | VM_PROT_NOCACHE) != 0) {
			entry->pa = 0;
			sched_preempt_enable();
			return -1;
		}
		entry->state = 5;
		sched_preempt_enable();
		return 0;
	}

	if(entry->state == 1) {
		if(!write || (!entry->cow && !entry->clean_file && (entry->dirty || entry->swap_be == NULL))) {
			sched_preempt_enable();
			return 0;
		}
		if(!entry->cow && !entry->clean_file) {
			int error;

			entry->dirty = 1;
			error	     = pmap_protect(proc->pmap, va, VM_PROT_READ | VM_PROT_WRITE);
			sched_preempt_enable();
			return error;
		}
		if(!entry->clean_file && vm_phys_refcount(entry->pa) <= 1) {
			int error;

			entry->cow   = 0;
			entry->dirty = 1;
			error	     = pmap_protect(proc->pmap, va, VM_PROT_READ | VM_PROT_WRITE);
			sched_preempt_enable();
			return error;
		}
		{
			unsigned int oldpa = entry->pa;
			vm_clock_remove(entry);
			entry->state = 3;
			vm_phys_pin(oldpa);
			sched_preempt_enable();
			page = vm_page_alloc_evict();
			if(page == NULL) {
				vm_phys_unpin(oldpa);
				vm_clock_add(entry);
				entry->state = 1;
				vm_entry_wake();
				return -1;
			}
			memcpy(page, (void*)oldpa, VM_PAGE_SIZE);
			vm_phys_unpin(oldpa);
		}
		pmap_remove(proc->pmap, va);
		vm_phys_free_page((void*)entry->pa);
		if(pmap_enter(proc->pmap, va, (unsigned int)page, VM_PROT_READ | VM_PROT_WRITE) != 0) {
			vm_phys_free_page(page);
			entry->pa    = 0;
			entry->state = entry->clean_file ? 4 : 0;
			vm_entry_wake();
			return -1;
		}
		entry->pa	  = (unsigned int)page;
		entry->cow	  = 0;
		entry->clean_file = 0;
		entry->dirty	  = 1;
		entry->referenced = 1;
		vm_clock_add(entry);
		entry->state = 1;
		vm_entry_wake();
		vm_stat_faults++;
		return 0;
	}

	if(entry->state == 4 && !write) {
		unsigned int pa = vm_file_cache_lookup_ref(entry->file_vnode, entry->file_off);
		if(pa != 0) {
			entry->state = 3;
			sched_preempt_enable();
			if(pmap_enter(proc->pmap, va, pa, VM_PROT_READ) != 0) {
				vm_phys_free_page((void*)pa);
				entry->state = 4;
				vm_entry_wake();
				return -1;
			}
			entry->pa	  = pa;
			entry->referenced = 1;
			vm_clock_add(entry);
			entry->state = 1;
			vm_entry_wake();
			vm_stat_faults++;
			return 0;
		}
	}

	oldstate     = entry->state;
	entry->state = 3;
	sched_preempt_enable();
	page = vm_page_alloc_evict();
	if(page == NULL) {
		entry->state = oldstate;
		vm_entry_wake();
		return -1;
	}

	if(oldstate == 2) {
		if(swap_extent_read(entry->swap_be, entry->swap_off, page, VM_PAGE_SIZE) != 0) {
			vm_phys_free_page(page);
			entry->state = oldstate;
			vm_entry_wake();
			return -1;
		}
		swap_stat_in(VM_PAGE_SIZE);
	} else if(oldstate == 4) {
		if(vm_file_read(entry->file_vnode, entry->file_off, page) != 0) {
			vm_phys_free_page(page);
			entry->state = oldstate;
			vm_entry_wake();
			return -1;
		}
		if(write) entry->clean_file = 0;
	}

	if(pmap_enter(proc->pmap, va, (unsigned int)page,
		      entry->clean_file || (oldstate == 2 && !write) ? VM_PROT_READ
								     : VM_PROT_READ | VM_PROT_WRITE) != 0) {
		vm_phys_free_page(page);
		entry->state = oldstate;
		vm_entry_wake();
		return -1;
	}
	entry->pa	  = (unsigned int)page;
	entry->cow	  = 0;
	entry->dirty	  = !(oldstate == 2 && !write);
	entry->referenced = 1;
	if(entry->clean_file) vm_phys_pin(entry->pa);
	vm_clock_add(entry);
	if(entry->clean_file) {
		vm_file_cache_add(entry->file_vnode, entry->file_off, entry->pa);
		vm_phys_unpin(entry->pa);
	}
	entry->state = 1;
	vm_entry_wake();
	vm_stat_faults++;
	return 0;
}

int vm_fault_range(struct proc* proc, const void* addr, size_t len, int write) {
	unsigned int start;
	unsigned int end;
	unsigned int va;

	if(proc == NULL || len == 0) return -1;
	start = (unsigned int)addr & ~VM_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)len + VM_PAGE_MASK) & ~VM_PAGE_MASK;
	if(end < start) return -1;
	for(va = start; va < end; va += VM_PAGE_SIZE) {
		if(vm_fault(proc, va, write) != 0) return -1;
	}
	return 0;
}

static struct vm_entry* vm_entry_lookup(struct proc* proc, unsigned int va) {
	struct vm_region* region;

	proc = vm_owner(proc);
	if(proc == NULL || proc->vmspace == NULL) return NULL;
	va &= ~VM_PAGE_MASK;
	for(region = proc->vmspace->regions; region != NULL; region = region->next) {
		if(va >= region->va && va < region->va + region->size)
			return &region->entries[(va - region->va) / VM_PAGE_SIZE];
	}
	return NULL;
}

int vm_addr_mapped(struct proc* proc, const void* addr, size_t len) {
	unsigned int start;
	unsigned int end;
	unsigned int va;

	proc = vm_owner(proc);
	if(!vm_paged_proc(proc) || proc->vmspace == NULL || len == 0) return 0;
	start = (unsigned int)addr & ~VM_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)len + VM_PAGE_MASK) & ~VM_PAGE_MASK;
	if(end < start) return 0;
	for(va = start; va < end; va += VM_PAGE_SIZE) {
		struct vm_entry* entry = vm_entry_lookup(proc, va);

		if(entry == NULL) return 0;
		if(entry->region->kind == VM_REGION_STACK) {
			unsigned int limit = VM_STACK_MAX;
			rlim_t	     cur   = proc->rlimit[RLIMIT_STACK].rlim_cur;
			if(cur != RLIM_INFINITY && cur >= 0 && (unsigned long)cur < limit) limit = (unsigned int)cur;
			if(limit < 32 * 1024) limit = 32 * 1024;
			if(va < VM_STACK_TOP - limit) return 0;
		}
	}
	return 1;
}

int vm_pin_range(struct proc* proc, const void* addr, size_t len, int write) {
	unsigned int start;
	unsigned int end;
	unsigned int va;

	if(proc == NULL || len == 0) return -1;
	start = (unsigned int)addr & ~VM_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)len + VM_PAGE_MASK) & ~VM_PAGE_MASK;
	if(end < start) return -1;
	for(va = start; va < end; va += VM_PAGE_SIZE) {
		struct vm_entry* entry;

		for(;;) {
			if(vm_fault(proc, va, write) != 0) goto fail;
			sched_preempt_disable();
			entry = vm_entry_lookup(proc, va);
			if(entry != NULL && entry->state == 1) {
				vm_phys_pin(entry->pa);
				sched_preempt_enable();
				break;
			}
			if(entry != NULL && entry->state == 5) {
				sched_preempt_enable();
				break;
			}
			sched_preempt_enable();
			if(entry == NULL) goto fail;
		}
	}
	return 0;
fail:
	if(va > start) vm_unpin_range(proc, (void*)start, va - start);
	return -1;
}

void vm_unpin_range(struct proc* proc, const void* addr, size_t len) {
	unsigned int start;
	unsigned int end;
	unsigned int va;

	if(proc == NULL || len == 0) return;
	start = (unsigned int)addr & ~VM_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)len + VM_PAGE_MASK) & ~VM_PAGE_MASK;
	if(end < start) return;
	for(va = start; va < end; va += VM_PAGE_SIZE) {
		struct vm_entry* entry = vm_entry_lookup(proc, va);
		if(entry != NULL && entry->state == 1) vm_phys_unpin(entry->pa);
	}
}

int vm_fork(struct proc* parent, struct proc* child) {
	struct vm_region* region;

	if(parent->vmspace == NULL) return 0;
	if(vm_space(child) == NULL) return -1;
	child->vmspace->bump = parent->vmspace->bump;

	for(region = parent->vmspace->regions; region != NULL; region = region->next) {
		struct vm_region* copy;
		int		  i;

		copy = vm_malloc_pressure(sizeof(*copy));
		if(copy == NULL) goto fail;
		memset(copy, 0, sizeof(*copy));
		copy->owner	= child;
		copy->kind	= region->kind;
		copy->prot	= region->prot;
		copy->va	= region->va;
		copy->size	= region->size;
		copy->npages	= region->npages;
		copy->phys_base = region->phys_base;
		copy->entries	= vm_malloc_pressure(sizeof(*copy->entries) * copy->npages);
		if(copy->entries == NULL) {
			free(copy);
			goto fail;
		}
		memset(copy->entries, 0, sizeof(*copy->entries) * copy->npages);
		for(i = 0; i < copy->npages; i++) {
			copy->entries[i].region	  = copy;
			copy->entries[i].va	  = copy->va + i * VM_PAGE_SIZE;
			copy->entries[i].swap_off = -1;
		}
		copy->nfile_vnodes = region->nfile_vnodes;
		for(i = 0; i < region->nfile_vnodes; i++) {
			copy->file_vnodes[i] = region->file_vnodes[i];
			vnode_get(copy->file_vnodes[i]);
		}
		copy->next		= child->vmspace->regions;
		child->vmspace->regions = copy;

		for(i = 0; i < region->npages; i++) {
			struct vm_entry* src = &region->entries[i];
			struct vm_entry* dst = &copy->entries[i];

			while(src->state == 3) vm_entry_wait(src);

			dst->clean_file = src->clean_file;
			dst->dirty	= src->dirty;
			dst->file_vnode = src->file_vnode;
			dst->file_off	= src->file_off;
			if(src->state == 0 || src->state == 4 || src->state == 5) {
				dst->state = src->state == 5 ? 0 : src->state;
				continue;
			}
			if(src->state == 2) {
				dst->swap_be  = src->swap_be;
				dst->swap_off = src->swap_off;
				dst->cow      = 1;
				dst->state    = 2;
				swap_extent_ref(dst->swap_be, dst->swap_off, VM_PAGE_SIZE);
				continue;
			}
			if(src->state == 1) {
				unsigned int pa = src->pa;

				if(src->swap_be != NULL && !src->dirty) {
					dst->swap_be  = src->swap_be;
					dst->swap_off = src->swap_off;
					swap_extent_ref(dst->swap_be, dst->swap_off, VM_PAGE_SIZE);
				}

				vm_phys_pin(pa);
				if(vm_phys_ref(pa) < 0) {
					vm_phys_unpin(pa);
					goto fail;
				}
				if(pmap_enter(child->pmap, dst->va, pa, VM_PROT_READ) != 0) {
					vm_phys_free_page((void*)pa);
					vm_phys_unpin(pa);
					goto fail;
				}
				pmap_protect(parent->pmap, src->va, VM_PROT_READ);
				if(src->state == 1 && src->pa == pa) src->cow = 1;
				dst->pa		= pa;
				dst->cow	= 1;
				dst->referenced = 1;
				vm_clock_add(dst);
				dst->state = 1;
				vm_phys_unpin(pa);
				continue;
			}
			goto fail;
		}
	}
	return 0;
fail:
	vm_space_free(child);
	return -1;
}

static struct vm_region* vm_region_new(struct proc* proc, unsigned int va, size_t size, int kind) {
	struct vm_region* region;
	int		  i;

	region = vm_malloc_pressure(sizeof(*region));
	if(region == NULL) return NULL;
	memset(region, 0, sizeof(*region));
	region->owner	= proc;
	region->va	= va;
	region->size	= size;
	region->kind	= kind;
	region->prot	= VM_PROT_READ | VM_PROT_WRITE;
	region->npages	= (int)(size / VM_PAGE_SIZE);
	region->entries = vm_malloc_pressure(sizeof(*region->entries) * region->npages);
	if(region->entries == NULL) {
		free(region);
		return NULL;
	}
	memset(region->entries, 0, sizeof(*region->entries) * region->npages);
	for(i = 0; i < region->npages; i++) {
		region->entries[i].region   = region;
		region->entries[i].va	    = va + i * VM_PAGE_SIZE;
		region->entries[i].swap_off = -1;
	}
	region->next	       = proc->vmspace->regions;
	proc->vmspace->regions = region;
	return region;
}

int vm_image_owned(struct proc* proc) {
	struct vm_region* region;

	if(proc == NULL || proc->vmspace == NULL) return 0;
	for(region = proc->vmspace->regions; region != NULL; region = region->next) {
		if(region->kind == VM_REGION_IMAGE) return 1;
	}
	return 0;
}

int vm_exec_setup(struct proc* proc, unsigned int* pages, size_t span, const struct vm_file_seg* segs, int nsegs) {
	struct vm_region* region;
	size_t		  size;
	int		  i;

	if(!vm_paged_proc(proc) || span == 0) return -1;
	if(span > VM_STACK_TOP - VM_STACK_MAX - VM_IMAGE_BASE) return -1;
	if(vm_space(proc) == NULL) return -1;

	size   = (span + VM_PAGE_MASK) & ~(size_t)VM_PAGE_MASK;
	region = vm_region_new(proc, VM_IMAGE_BASE, size, VM_REGION_IMAGE);
	if(region == NULL) return -1;
	for(i = 0; i < nsegs && region->nfile_vnodes < 8; i++) {
		region->file_vnodes[region->nfile_vnodes++] = segs[i].vnode;
		vnode_get(segs[i].vnode);
	}

	for(i = 0; i < region->npages; i++) {
		struct vm_entry* entry = &region->entries[i];
		void*		 page;
		int		 j;

		for(j = 0; j < nsegs; j++) {
			if(entry->va >= segs[j].va && entry->va + VM_PAGE_SIZE <= segs[j].va + segs[j].filesz) {
				entry->clean_file = 1;
				entry->file_vnode = segs[j].vnode;
				entry->file_off	  = segs[j].off + (long)(entry->va - segs[j].va);
				break;
			}
		}
		if(entry->clean_file) {
			unsigned int pa = vm_file_cache_lookup_ref(entry->file_vnode, entry->file_off);
			if(pa != 0) {
				if(pmap_enter(proc->pmap, entry->va, pa, VM_PROT_READ) != 0) {
					vm_phys_free_page((void*)pa);
					goto fail;
				}
				entry->pa	  = pa;
				entry->state	  = 1;
				entry->referenced = 1;
				vm_clock_add(entry);
				continue;
			}
		}
		if(entry->clean_file) {
			entry->state = 4;
			continue;
		}
		if(pages[i] == 0) continue;
		{
			const unsigned char* src = (const unsigned char*)pages[i];
			size_t		     k;
			int		     zero = 1;

			for(k = 0; k < VM_PAGE_SIZE; k++) {
				if(src[k] != 0) {
					zero = 0;
					break;
				}
			}
			if(zero) continue;
		}
		page	 = (void*)pages[i];
		pages[i] = 0;
		if(pmap_enter(proc->pmap, entry->va, (unsigned int)page,
			      entry->clean_file ? VM_PROT_READ : region->prot) != 0) {
			vm_phys_free_page(page);
			goto fail;
		}
		entry->pa	  = (unsigned int)page;
		entry->state	  = 1;
		entry->referenced = 1;
		if(entry->clean_file) vm_phys_pin(entry->pa);
		vm_clock_add(entry);
		if(entry->clean_file) {
			vm_file_cache_add(entry->file_vnode, entry->file_off, entry->pa);
			vm_phys_unpin(entry->pa);
		}
	}

	if(vm_region_new(proc, VM_STACK_TOP - VM_STACK_MAX, VM_STACK_MAX, VM_REGION_STACK) == NULL) goto fail;
	return 0;
fail:
	vm_space_free(proc);
	return -1;
}

#else

int vm_paged_possible(void) {
	return 0;
}
int vm_exec_setup(struct proc* proc, unsigned int* pages, size_t span, const struct vm_file_seg* segs, int nsegs) {
	(void)proc;
	(void)pages;
	(void)span;
	(void)segs;
	(void)nsegs;
	return -1;
}
int vm_image_owned(struct proc* proc) {
	(void)proc;
	return 0;
}
int vm_paged_proc(struct proc* proc) {
	(void)proc;
	return 0;
}
void* vm_halloc(struct proc* proc, size_t size) {
	(void)proc;
	(void)size;
	return NULL;
}
int vm_hfree(struct proc* proc, void* ptr) {
	(void)proc;
	(void)ptr;
	return 0;
}
void* vm_mmap(struct proc* proc, struct vnode* vnode, size_t span, const struct mmap_seg* segs, int nsegs) {
	(void)proc;
	(void)vnode;
	(void)span;
	(void)segs;
	(void)nsegs;
	return NULL;
}

void* vm_mmap_device(struct proc* proc, unsigned int phys, size_t span) {
	(void)proc;
	(void)phys;
	(void)span;
	return NULL;
}
int vm_munmap(struct proc* proc, void* ptr) {
	(void)proc;
	(void)ptr;
	return 0;
}
void vm_space_free(struct proc* proc) {
	(void)proc;
}
int vm_fault(struct proc* proc, unsigned int va, int write) {
	(void)proc;
	(void)va;
	(void)write;
	return -1;
}
int vm_fault_range(struct proc* proc, const void* addr, size_t len, int write) {
	(void)proc;
	(void)addr;
	(void)len;
	(void)write;
	return -1;
}
int vm_pin_range(struct proc* proc, const void* addr, size_t len, int write) {
	(void)proc;
	(void)addr;
	(void)len;
	(void)write;
	return -1;
}
void vm_unpin_range(struct proc* proc, const void* addr, size_t len) {
	(void)proc;
	(void)addr;
	(void)len;
}
int vm_addr_mapped(struct proc* proc, const void* addr, size_t len) {
	(void)proc;
	(void)addr;
	(void)len;
	return 0;
}
int vm_pressure_relief(void) {
	return 0;
}
void* vm_malloc_pressure(size_t size) {
	return malloc(size);
}
int vm_fork(struct proc* parent, struct proc* child) {
	(void)parent;
	(void)child;
	return 0;
}

#endif
