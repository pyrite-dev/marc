#include <machine/cpu.h>
#include <machine/pmap.h>
#include <machine/param.h>

#include <sys/panic.h>
#include <sys/vm.h>
#include <sys/thread.h>
#include <sys/interrupt.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define PAGE_SHIFT 12
#define PAGE_SIZE  (1U << PAGE_SHIFT)
#define PAGE_MASK  (PAGE_SIZE - 1)
#define PD_ENTRIES 1024
#define PT_ENTRIES 1024

#define PTE_PRESENT  (1U << 0)
#define PTE_WRITE    (1U << 1)
#define PTE_USER     (1U << 2)
#define PTE_PCD	     (1U << 4)
#define PTE_ACCESSED (1U << 5)

struct page_alloc {
	struct page_alloc* next;
	void*		   raw;
	void*		   page;
};

static struct pmap   kernel_pmap;
static unsigned int* kernel_pd;
static pmap_t	     active_pmap;
static pmap_t	     all_pmaps;

static struct page_alloc* page_allocs;

extern unsigned int i386_phys_end;

static void write_cr3(unsigned int value) {
	__asm__ __volatile__("mov %0, %%cr3" ::"r"(value) : "memory");
}

static void invlpg(unsigned int addr) {
	unsigned int cr3;

	/* 486+ */
	if(i386_cpu_features() & I386_CPU_CPUID) {
		__asm__ __volatile__("invlpg (%0)" ::"r"(addr) : "memory");
	} else {
		__asm__ __volatile__("mov %%cr3, %0" : "=r"(cr3));
		write_cr3(cr3);
	}
}

static void* pmap_alloc_page(void) {
#if VM_PAGED_POSSIBLE
	void* page = vm_phys_alloc_page();

	while(page == NULL && intr_nesting == 0 && thread_current() != NULL &&
	      thread_current()->preempt == 0 && vm_pressure_relief()) {
		page = vm_phys_alloc_page();
	}
	return page;
#else
	struct page_alloc* alloc;
	unsigned int	   raw;
	unsigned int	   page;

	raw = (unsigned int)vm_malloc_pressure(PAGE_SIZE * 2);
	if(raw == 0) return NULL;

	page = (raw + PAGE_MASK) & ~PAGE_MASK;

	alloc = vm_malloc_pressure(sizeof(*alloc));
	if(alloc == NULL) {
		free((void*)raw);
		return NULL;
	}

	memset((void*)page, 0, PAGE_SIZE);

	alloc->raw  = (void*)raw;
	alloc->page = (void*)page;
	alloc->next = page_allocs;
	page_allocs = alloc;

	return (void*)page;
#endif
}

static void pmap_free_page(void* page) {
#if VM_PAGED_POSSIBLE
	vm_phys_free_page(page);
#else
	struct page_alloc** link;

	for(link = &page_allocs; *link != NULL; link = &(*link)->next) {
		struct page_alloc* alloc = *link;

		if(alloc->page != page) continue;

		*link = alloc->next;
		free(alloc->raw);
		free(alloc);
		return;
	}
#endif
}

static int pmap_map_identity(pmap_t pmap, unsigned int start, unsigned int end, unsigned int flags) {
	unsigned int addr;

	start &= ~PAGE_MASK;
	end = (end + PAGE_MASK) & ~PAGE_MASK;

	for(addr = start; addr < end; addr += PAGE_SIZE) {
		unsigned int  pdi = addr >> 22;
		unsigned int  pti = (addr >> PAGE_SHIFT) & (PT_ENTRIES - 1);
		unsigned int* pt;

		if(!(pmap->pd[pdi] & PTE_PRESENT)) {
			if(pmap != &kernel_pmap && kernel_pd != NULL && (kernel_pd[pdi] & PTE_PRESENT)) {
				/* share the kernel PT; a private copy can be freed
				 * by pmap_destroy while kernel code still needs it */
				pmap->pd[pdi] = kernel_pd[pdi];
			} else {
				pt = pmap_alloc_page();
				if(pt == NULL) return -1;

				pmap->pd[pdi] = (unsigned int)pt | PTE_PRESENT | PTE_WRITE;
			}
		}

		pt = (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);

		pt[pti] = (addr & ~PAGE_MASK) | PTE_PRESENT | PTE_WRITE | flags;
	}

	return 0;
}

static void pmap_enable(void) {
	unsigned int cr0;

	__asm__ __volatile__("mov %%cr0, %0" : "=r"(cr0));
	cr0 |= 0x80000000U; /* PG */
	__asm__ __volatile__("mov %0, %%cr0" ::"r"(cr0) : "memory");
}

pmap_t pmap_kernel(void) {
	return &kernel_pmap;
}

pmap_t pmap_current(void) {
	return active_pmap;
}

void pmap_bootstrap(void) {
	unsigned int phys_end = i386_phys_end;

	if(phys_end == 0) phys_end = 0x1000000U;
	if(phys_end <= 0x100000U) phys_end = 0x1000000U;

	kernel_pd = pmap_alloc_page();
	if(kernel_pd == NULL) panic("pmap_bootstrap: no memory");

	kernel_pmap.pd = kernel_pd;

	if(pmap_map_identity(&kernel_pmap, 0, phys_end, 0) != 0) panic("pmap_bootstrap: no memory");

	active_pmap = &kernel_pmap;

	write_cr3((unsigned int)kernel_pd);
	pmap_enable();
}

int pmap_map_kernel(unsigned int addr, unsigned int size) {
	unsigned int page;
	unsigned int end;
	pmap_t	     pmap;

	if(size == 0) return 0;
	if(addr + size < addr) return -1;

	if(pmap_map_identity(&kernel_pmap, addr, addr + size, PTE_PCD) != 0) return -1;

	/* pmaps created earlier copied the old PDEs; a kernel mapping
	 * (e.g. the VBE linear framebuffer) must reach them too, or
	 * kernel code faults on it while such a pmap is active */
	for(pmap = all_pmaps; pmap != NULL; pmap = pmap->next) {
		if(pmap_map_identity(pmap, addr, addr + size, PTE_PCD) != 0) return -1;
	}

	end = (addr + size + PAGE_MASK) & ~PAGE_MASK;
	for(page = addr & ~PAGE_MASK; page < end; page += PAGE_SIZE) {
		invlpg(page);
	}

	return 0;
}

pmap_t pmap_create(void) {
	pmap_t	      pmap;
	unsigned int* pd;

	pmap = vm_malloc_pressure(sizeof(*pmap));
	if(pmap == NULL) return NULL;

	pd = pmap_alloc_page();
	if(pd == NULL) {
		free(pmap);
		return NULL;
	}

	memcpy(pd, kernel_pd, PAGE_SIZE);

	pmap->pd   = pd;
	pmap->refs = 1;
	pmap->next = all_pmaps;
	all_pmaps  = pmap;

	return pmap;
}

void pmap_ref(pmap_t pmap) {
	if(pmap == NULL || pmap == &kernel_pmap) return;

	pmap->refs++;
}

void pmap_destroy(pmap_t pmap) {
	int i;

	if(pmap == NULL || pmap == &kernel_pmap) return;
	if(pmap->refs <= 0) return; /* double destroy */

	if(--pmap->refs > 0) return;

	if(pmap == active_pmap) pmap_activate(&kernel_pmap);

	{
		pmap_t* link;

		for(link = &all_pmaps; *link != NULL; link = &(*link)->next) {
			if(*link != pmap) continue;

			*link = pmap->next;
			break;
		}
	}

	for(i = 0; i < PD_ENTRIES; i++) {
		unsigned int pde = pmap->pd[i];
		int	     j;

		if(!(pde & PTE_PRESENT)) continue;

		/* never free a PT the kernel pmap references, at any index */
		for(j = 0; j < PD_ENTRIES; j++) {
			if((pde & ~PAGE_MASK) == (kernel_pd[j] & ~PAGE_MASK)) break;
		}
		if(j < PD_ENTRIES) continue;

		pmap_free_page((void*)(pde & ~PAGE_MASK));
	}

	if(pmap->pd != kernel_pd) pmap_free_page(pmap->pd);
	free(pmap);
}

void pmap_activate(pmap_t pmap) {
	if(pmap == NULL) pmap = &kernel_pmap;
	if(pmap == active_pmap) return;

	active_pmap = pmap;

	write_cr3((unsigned int)pmap->pd);
}

int pmap_map_user(pmap_t pmap, const void* addr, size_t size) {
	unsigned int start;
	unsigned int end;
	unsigned int page;

	if(pmap == NULL || pmap == &kernel_pmap || size == 0) return 0;

	if((unsigned int)addr >= VM_USER_TOP) return -1;
	if(size > (size_t)(VM_USER_TOP - (unsigned int)addr)) return -1;

	start = (unsigned int)addr & ~PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)size + PAGE_MASK) & ~PAGE_MASK;

	if(end < start) return -1;

	for(page = start; page < end; page += PAGE_SIZE) {
		unsigned int  pdi = page >> 22;
		unsigned int  pti = (page >> PAGE_SHIFT) & (PT_ENTRIES - 1);
		unsigned int* pt;

		if((pmap->pd[pdi] & ~PAGE_MASK) == (kernel_pd[pdi] & ~PAGE_MASK)) {
			pt = pmap_alloc_page();
			if(pt == NULL) return -1;

			if(kernel_pd[pdi] & PTE_PRESENT) {
				memcpy(pt, (void*)(kernel_pd[pdi] & ~PAGE_MASK), PAGE_SIZE);
			}

			pmap->pd[pdi] = (unsigned int)pt | PTE_PRESENT | PTE_WRITE | PTE_USER;
		}

		if(!(pmap->pd[pdi] & PTE_PRESENT)) return -1;

		pt = (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);

		pt[pti] = (page & ~PAGE_MASK) | PTE_PRESENT | PTE_WRITE | PTE_USER;

		if(pmap == active_pmap) invlpg(page);
	}

	return 0;
}

void pmap_unmap_user(pmap_t pmap, const void* addr, size_t size) {
	unsigned int start;
	unsigned int end;
	unsigned int page;

	if(pmap == NULL || pmap == &kernel_pmap || size == 0) return;

	start = (unsigned int)addr & ~PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)size + PAGE_MASK) & ~PAGE_MASK;

	if(end < start) return;

	for(page = start; page < end; page += PAGE_SIZE) {
		unsigned int  pdi = page >> 22;
		unsigned int  pti = (page >> PAGE_SHIFT) & (PT_ENTRIES - 1);
		unsigned int* pt;

		if((pmap->pd[pdi] & ~PAGE_MASK) == (kernel_pd[pdi] & ~PAGE_MASK)) continue;
		if(!(pmap->pd[pdi] & PTE_PRESENT)) continue;

		pt = (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);

		if(kernel_pd[pdi] & PTE_PRESENT) {
			unsigned int* kpt = (unsigned int*)(kernel_pd[pdi] & ~PAGE_MASK);

			pt[pti] = kpt[pti];
		} else {
			pt[pti] = 0;
		}

		if(pmap == active_pmap) invlpg(page);
	}
}

int pmap_user_ok(pmap_t pmap, const void* addr, size_t size, int write) {
	unsigned int start;
	unsigned int end;
	unsigned int page;

	if(pmap == NULL || pmap == &kernel_pmap) return 0;
	if(size == 0) return 1;

	if((unsigned int)addr >= VM_USER_TOP) return 0;
	if(size > (size_t)(VM_USER_TOP - (unsigned int)addr)) return 0;

	start = (unsigned int)addr & ~PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)size + PAGE_MASK) & ~PAGE_MASK;

	if(end < start || end > VM_USER_TOP) return 0;

	for(page = start; page < end; page += PAGE_SIZE) {
		unsigned int  pdi = page >> 22;
		unsigned int  pti = (page >> PAGE_SHIFT) & (PT_ENTRIES - 1);
		unsigned int  pde = pmap->pd[pdi];
		unsigned int* pt;
		unsigned int  pte;

		if(!(pde & PTE_PRESENT) || !(pde & PTE_USER)) return 0;

		pt  = (unsigned int*)(pde & ~PAGE_MASK);
		pte = pt[pti];

		if(!(pte & PTE_PRESENT) || !(pte & PTE_USER)) return 0;
		if(write && !(pte & PTE_WRITE)) return 0;
	}

	return 1;
}

int pmap_mmu_present(void) {
	return 1;
}

#if VM_PAGED_POSSIBLE
static unsigned int* pmap_private_pt(pmap_t pmap, unsigned int pdi) {
	unsigned int* pt;

	if((pmap->pd[pdi] & ~PAGE_MASK) == (kernel_pd[pdi] & ~PAGE_MASK)) {
		pt = pmap_alloc_page();
		if(pt == NULL) return NULL;

		if(kernel_pd[pdi] & PTE_PRESENT) {
			memcpy(pt, (void*)(kernel_pd[pdi] & ~PAGE_MASK), PAGE_SIZE);
		}

		pmap->pd[pdi] = (unsigned int)pt | PTE_PRESENT | PTE_WRITE | PTE_USER;
	}

	if(!(pmap->pd[pdi] & PTE_PRESENT)) return NULL;

	return (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);
}

int pmap_enter(pmap_t pmap, unsigned int va, unsigned int pa, int prot) {
	unsigned int  pdi = va >> 22;
	unsigned int  pti = (va >> PAGE_SHIFT) & (PT_ENTRIES - 1);
	unsigned int* pt;
	unsigned int  flags = PTE_PRESENT | PTE_USER;

	if(pmap == NULL || pmap == &kernel_pmap) return -1;
	if(va >= VM_USER_TOP) return -1;
	if(prot & VM_PROT_WRITE) flags |= PTE_WRITE;
	if(prot & VM_PROT_NOCACHE) flags |= PTE_PCD;

	pt = pmap_private_pt(pmap, pdi);
	if(pt == NULL) return -1;

	pt[pti] = (pa & ~PAGE_MASK) | flags;

	if(pmap == active_pmap) invlpg(va & ~PAGE_MASK);

	return 0;
}

void pmap_remove(pmap_t pmap, unsigned int va) {
	unsigned int  pdi = va >> 22;
	unsigned int  pti = (va >> PAGE_SHIFT) & (PT_ENTRIES - 1);
	unsigned int* pt;

	if(pmap == NULL || pmap == &kernel_pmap) return;
	if(va >= VM_USER_TOP) return;
	if(!(pmap->pd[pdi] & PTE_PRESENT)) return;
	if((pmap->pd[pdi] & ~PAGE_MASK) == (kernel_pd[pdi] & ~PAGE_MASK)) return;

	pt = (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);

	if(kernel_pd[pdi] & PTE_PRESENT) {
		unsigned int* kpt = (unsigned int*)(kernel_pd[pdi] & ~PAGE_MASK);

		pt[pti] = kpt[pti];
	} else {
		pt[pti] = 0;
	}

	if(pmap == active_pmap) invlpg(va & ~PAGE_MASK);
}

int pmap_protect(pmap_t pmap, unsigned int va, int prot) {
	unsigned int  pdi = va >> 22;
	unsigned int  pti = (va >> PAGE_SHIFT) & (PT_ENTRIES - 1);
	unsigned int* pt;

	if(pmap == NULL || pmap == &kernel_pmap) return -1;
	if(va >= VM_USER_TOP) return -1;
	if(!(pmap->pd[pdi] & PTE_PRESENT)) return -1;
	if((pmap->pd[pdi] & ~PAGE_MASK) == (kernel_pd[pdi] & ~PAGE_MASK)) return -1;

	pt = (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);

	if(!(pt[pti] & PTE_PRESENT)) return -1;

	if(prot & VM_PROT_WRITE) {
		pt[pti] |= PTE_WRITE;
	} else {
		pt[pti] &= ~PTE_WRITE;
	}

	if(pmap == active_pmap) invlpg(va & ~PAGE_MASK);

	return 0;
}

int pmap_extract(pmap_t pmap, unsigned int va, unsigned int* pap) {
	unsigned int  pdi = va >> 22;
	unsigned int  pti = (va >> PAGE_SHIFT) & (PT_ENTRIES - 1);
	unsigned int* pt;

	if(pmap == NULL || pap == NULL) return -1;
	if(!(pmap->pd[pdi] & PTE_PRESENT)) return -1;

	pt = (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);

	if(!(pt[pti] & PTE_PRESENT)) return -1;

	*pap = (pt[pti] & ~PAGE_MASK) | (va & PAGE_MASK);

	return 0;
}

int pmap_clear_referenced(pmap_t pmap, unsigned int va) {
	unsigned int  pdi = va >> 22;
	unsigned int  pti = (va >> PAGE_SHIFT) & (PT_ENTRIES - 1);
	unsigned int* pt;
	int	      referenced;

	if(pmap == NULL || pmap == &kernel_pmap) return 0;
	if(va >= VM_USER_TOP) return 0;
	if(!(pmap->pd[pdi] & PTE_PRESENT)) return 0;
	if((pmap->pd[pdi] & ~PAGE_MASK) == (kernel_pd[pdi] & ~PAGE_MASK)) return 0;

	pt = (unsigned int*)(pmap->pd[pdi] & ~PAGE_MASK);

	if(!(pt[pti] & PTE_PRESENT)) return 0;

	referenced = (pt[pti] & PTE_ACCESSED) != 0;
	pt[pti] &= ~PTE_ACCESSED;

	return referenced;
}

#else

int pmap_enter(pmap_t pmap, unsigned int va, unsigned int pa, int prot) {
	(void)pmap;
	(void)va;
	(void)pa;
	(void)prot;
	return -1;
}

void pmap_remove(pmap_t pmap, unsigned int va) {
	(void)pmap;
	(void)va;
}

int pmap_protect(pmap_t pmap, unsigned int va, int prot) {
	(void)pmap;
	(void)va;
	(void)prot;
	return -1;
}

int pmap_extract(pmap_t pmap, unsigned int va, unsigned int* pap) {
	(void)pmap;
	(void)va;
	(void)pap;
	return -1;
}

int pmap_clear_referenced(pmap_t pmap, unsigned int va) {
	(void)pmap;
	(void)va;
	return 0;
}

#endif
