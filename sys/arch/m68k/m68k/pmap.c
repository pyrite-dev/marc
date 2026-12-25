#include <machine/pmap.h>
#include <sys/vm.h>
#include <machine/cpu.h>

#include <sys/interrupt.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define PMAP_PAGE_SHIFT 12
#define PMAP_PAGE_SIZE	(1U << PMAP_PAGE_SHIFT)
#define PMAP_PAGE_MASK	(PMAP_PAGE_SIZE - 1)

#define PMAP_A_ENTRIES 1024
#define PMAP_B_ENTRIES 1024

#define PMAP_A_INDEX(addr) (((addr) >> 22) & (PMAP_A_ENTRIES - 1))
#define PMAP_B_INDEX(addr) (((addr) >> PMAP_PAGE_SHIFT) & (PMAP_B_ENTRIES - 1))

#define PMMU_DT_MASK  0x3U
#define PMMU_DT_PAGE  0x1U
#define PMMU_DT_SHORT 0x2U

#define PMMU_DESC_M  0x10U /* modified */
#define PMMU_DESC_U  0x08U /* used */
#define PMMU_DESC_WP 0x04U /* write protected */

#define PMMU_PAGE_DESC(pa)  (((pa) & 0xffffff00U) | PMMU_DESC_M | PMMU_DESC_U | PMMU_DT_PAGE)
#define PMMU_TABLE_DESC(pa) (((pa) & 0xfffffff0U) | PMMU_DESC_U | PMMU_DT_SHORT)
#define PMMU_TABLE_ADDR(d)  ((d) & 0xfffffff0U)

/* Root pointer attributes: lower index limit 0, short format table. */
#define PMMU_ROOT_ATTR	  0x80000002U
#define PMMU_ROOT_ATTR_SG 0x80000202U

/*
 * Translation Control: enable, supervisor uses CRP (the kernel runs in the
 * current process map), 4KB pages, A index 10 bits, B index 10 bits.
 */
#define PMMU_TC_VALUE 0x80c0aa00U

static struct pmap   kernel_pmap;
static unsigned int* kernel_root; /* kernel mappings shared by every pmap */
static pmap_t	     active_pmap;
static int	     pmap_hw;

volatile unsigned int m68k_probe_recover_pc;
volatile int	      m68k_probe_faulted;
unsigned int	      m68k_probe_tc;

int _m68k_mmu_probe(void);

/* tables are page-aligned so a user page never shares one with the heap */
struct pmap_table_alloc {
	struct pmap_table_alloc* next;
	void*			 raw;
	unsigned int*		 table;
};

static struct pmap_table_alloc* pmap_table_allocs;

static unsigned int* pmap_alloc_table(void) {
	struct pmap_table_alloc* alloc;
	unsigned char*		 raw;
	unsigned int		 addr;

	raw = malloc(PMAP_PAGE_SIZE * 2);
	if(raw == NULL) return NULL;

	alloc = malloc(sizeof(*alloc));
	if(alloc == NULL) {
		free(raw);
		return NULL;
	}

	addr = ((unsigned int)raw + PMAP_PAGE_MASK) & ~PMAP_PAGE_MASK;

	memset((unsigned int*)addr, 0, PMAP_PAGE_SIZE);

	alloc->raw	  = raw;
	alloc->table	  = (unsigned int*)addr;
	alloc->next	  = pmap_table_allocs;
	pmap_table_allocs = alloc;

	return (unsigned int*)addr;
}

static void pmap_free_table(unsigned int* table) {
	struct pmap_table_alloc** link;

	if(table == NULL) return;

	for(link = &pmap_table_allocs; *link != NULL; link = &(*link)->next) {
		struct pmap_table_alloc* alloc = *link;

		if(alloc->table != table) continue;

		*link = alloc->next;
		free(alloc->raw);
		free(alloc);
		return;
	}
}

static unsigned int* pmap_table_at(unsigned int entry) {
	if((entry & PMMU_DT_MASK) != PMMU_DT_SHORT) return NULL;

	return (unsigned int*)PMMU_TABLE_ADDR(entry);
}

static unsigned int* pmap_leaf(pmap_t pmap, unsigned int va, int create) {
	unsigned int  ai;
	unsigned int* leaf;
	unsigned int* kleaf;

	ai    = PMAP_A_INDEX(va);
	leaf  = pmap_table_at(pmap->root[ai]);
	kleaf = kernel_root != NULL ? pmap_table_at(kernel_root[ai]) : NULL;

	if(leaf != NULL) {
		/* a leaf inherited from the kernel is shared: never modify it */
		if(pmap != &kernel_pmap && leaf == kleaf) {
			if(!create) return NULL;

			leaf = pmap_alloc_table();
			if(leaf == NULL) return NULL;

			memcpy(leaf, kleaf, PMAP_PAGE_SIZE);
			pmap->root[ai] = PMMU_TABLE_DESC((unsigned int)leaf);
		}
		return leaf;
	}
	if(!create) return NULL;

	leaf = pmap_alloc_table();
	if(leaf == NULL) return NULL;

	pmap->root[ai] = PMMU_TABLE_DESC((unsigned int)leaf);
	return leaf;
}

static int pmap_map_range(unsigned int* root, unsigned int addr, size_t size) {
	unsigned int start;
	unsigned int end;
	unsigned int page;

	if(root == NULL) return -1;
	if(size == 0) return 0;
	if((unsigned int)addr + (unsigned int)size < (unsigned int)addr) return -1;

	start = (unsigned int)addr & ~PMAP_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)size + PMAP_PAGE_MASK) & ~PMAP_PAGE_MASK;

	if(end < start) return -1;

	for(page = start; page != end; page += PMAP_PAGE_SIZE) {
		unsigned int  ai   = PMAP_A_INDEX(page);
		unsigned int  bi   = PMAP_B_INDEX(page);
		unsigned int* leaf = pmap_table_at(root[ai]);

		if(leaf == NULL) {
			leaf = pmap_alloc_table();
			if(leaf == NULL) return -1;

			root[ai] = PMMU_TABLE_DESC((unsigned int)leaf);
		}

		leaf[bi] = PMMU_PAGE_DESC(page);
	}

	return 0;
}

static void pmap_pmmu_flush(void) {
	__asm__ __volatile__(".word 0xf000\n\t.word 0x2400" ::: "memory");
}

static void pmap_load_crp(unsigned int* root) {
	unsigned int regs[2];

	regs[0] = PMMU_ROOT_ATTR;
	regs[1] = (unsigned int)root;
	__asm__ __volatile__("moveal %0,%%a0\n\t.word 0xf010\n\t.word 0x4c00" ::"a"(regs) : "a0", "memory");
}

static void pmap_load_srp(unsigned int* root) {
	unsigned int regs[2];

	regs[0] = PMMU_ROOT_ATTR_SG;
	regs[1] = (unsigned int)root;
	__asm__ __volatile__("moveal %0,%%a0\n\t.word 0xf010\n\t.word 0x4800" ::"a"(regs) : "a0", "memory");
}

static void pmap_load_tc(unsigned int tc) {
	__asm__ __volatile__("moveal %0,%%a0\n\t.word 0xf010\n\t.word 0x4000" ::"a"(&tc) : "a0", "memory");
}

static void pmap_load_tt(int which, unsigned int value) {
	if(which == 0)
		__asm__ __volatile__("moveal %0,%%a0\n\t.word 0xf010\n\t.word 0x0800" ::"a"(&value) : "a0", "memory");
	else
		__asm__ __volatile__("moveal %0,%%a0\n\t.word 0xf010\n\t.word 0x0c00" ::"a"(&value) : "a0", "memory");
}

static int pmap_probe_pmmu(void) {
	return _m68k_mmu_probe();
}

pmap_t pmap_kernel(void) {
	return &kernel_pmap;
}

int pmap_mmu_present(void) {
	return pmap_hw;
}

void pmap_bootstrap(void) {
	int type;

	kernel_pmap.refs = 1;

	if(m68k_cpu != M68K_CPU_68020 && m68k_cpu != M68K_CPU_68030) return;

	type = pmap_probe_pmmu();
	if(type == 0) return;

	m68k_cpu = type == 2 ? M68K_CPU_68030 : M68K_CPU_68020;

	kernel_root = pmap_alloc_table();

	if(kernel_root == NULL) return;

	pmap_hw = 1;
}

void pmap_start(void) {
	if(!pmap_hw) return;

	/* The ROM may have left the PMMU enabled with its own tree. */
	pmap_load_tc(0);

	if(m68k_cpu == M68K_CPU_68030) {
		pmap_load_tt(0, 0);
		pmap_load_tt(1, 0);
	}

	pmap_load_crp(kernel_root);
	pmap_load_srp(kernel_root);
	pmap_pmmu_flush();
	pmap_load_tc(PMMU_TC_VALUE);

	active_pmap = &kernel_pmap;
}

int pmap_map_kernel(unsigned int addr, size_t size) {
	intr_flags_t flags;
	int	     error;

	if(!pmap_hw) return 0;

	flags = _intr_save();
	error = pmap_map_range(kernel_root, addr, size);
	if(error == 0) pmap_pmmu_flush();
	_intr_restore(flags);

	return error;
}

pmap_t pmap_create(void) {
	pmap_t pmap;

	pmap = malloc(sizeof(*pmap));
	if(pmap == NULL) return NULL;

	memset(pmap, 0, sizeof(*pmap));
	pmap->refs = 1;

	if(pmap_hw) {
		pmap->root = pmap_alloc_table();
		if(pmap->root == NULL) {
			free(pmap);
			return NULL;
		}
		if(kernel_root != NULL) memcpy(pmap->root, kernel_root, PMAP_PAGE_SIZE);
	}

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

	if(pmap->root != NULL) {
		for(i = 0; i < PMAP_A_ENTRIES; i++) {
			unsigned int* leaf = pmap_table_at(pmap->root[i]);

			if(leaf == NULL) continue;
			if(kernel_root != NULL && leaf == pmap_table_at(kernel_root[i])) continue;

			pmap_free_table(leaf);
		}

		pmap_free_table(pmap->root);
	}

	free(pmap);
}

void pmap_activate(pmap_t pmap) {
	intr_flags_t flags;

	if(!pmap_hw) return;

	if(pmap == NULL) pmap = &kernel_pmap;
	if(pmap == active_pmap) return;

	flags = _intr_save();
	pmap_load_crp(pmap == &kernel_pmap ? kernel_root : pmap->root);
	pmap_pmmu_flush();
	active_pmap = pmap;
	_intr_restore(flags);
}

int pmap_map_user(pmap_t pmap, const void* addr, size_t size) {
	unsigned int start;
	unsigned int end;
	unsigned int page;
	intr_flags_t flags;
	int	     error = 0;

	if(pmap == NULL || pmap == &kernel_pmap || size == 0) return 0;
	if(!pmap_hw || pmap->root == NULL) return 0;
	if((unsigned int)addr + (unsigned int)size < (unsigned int)addr) return -1;

	start = (unsigned int)addr & ~PMAP_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)size + PMAP_PAGE_MASK) & ~PMAP_PAGE_MASK;
	if(end < start) return -1;

	flags = _intr_save();
	for(page = start; page != end; page += PMAP_PAGE_SIZE) {
		unsigned int* leaf = pmap_leaf(pmap, page, 1);

		if(leaf == NULL) {
			error = -1;
			break;
		}
		leaf[PMAP_B_INDEX(page)] = PMMU_PAGE_DESC(page);
	}
	if(error == 0 && pmap == active_pmap) pmap_pmmu_flush();
	_intr_restore(flags);

	return error;
}

void pmap_unmap_user(pmap_t pmap, const void* addr, size_t size) {
	unsigned int start;
	unsigned int end;
	unsigned int page;
	intr_flags_t flags;

	if(pmap == NULL || pmap == &kernel_pmap || size == 0) return;
	if(!pmap_hw || pmap->root == NULL) return;
	if((unsigned int)addr + (unsigned int)size < (unsigned int)addr) return;

	start = (unsigned int)addr & ~PMAP_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)size + PMAP_PAGE_MASK) & ~PMAP_PAGE_MASK;
	if(end < start) return;

	flags = _intr_save();
	for(page = start; page != end; page += PMAP_PAGE_SIZE) {
		unsigned int* leaf = pmap_leaf(pmap, page, 0);

		if(leaf == NULL) continue;
		leaf[PMAP_B_INDEX(page)] = 0;
	}
	if(pmap == active_pmap) pmap_pmmu_flush();
	_intr_restore(flags);
}

int pmap_user_ok(pmap_t pmap, const void* addr, size_t size, int write) {
	unsigned int start;
	unsigned int end;
	unsigned int page;

	if(pmap == NULL || pmap == &kernel_pmap) return 0;
	if(size == 0) return 1;
	if(!pmap_hw || pmap->root == NULL) return 1;
	if((unsigned int)addr + (unsigned int)size < (unsigned int)addr) return 0;

	start = (unsigned int)addr & ~PMAP_PAGE_MASK;
	end   = ((unsigned int)addr + (unsigned int)size + PMAP_PAGE_MASK) & ~PMAP_PAGE_MASK;
	if(end < start) return 0;

	for(page = start; page != end; page += PMAP_PAGE_SIZE) {
		unsigned int  ai   = PMAP_A_INDEX(page);
		unsigned int  bi   = PMAP_B_INDEX(page);
		unsigned int* leaf = pmap_table_at(pmap->root[ai]);
		unsigned int  desc;

		if(leaf == NULL) return 0;

		desc = leaf[bi];
		if((desc & PMMU_DT_MASK) != PMMU_DT_PAGE) return 0;
		if(write && (desc & PMMU_DESC_WP)) return 0;
	}

	return 1;
}

int pmap_enter(pmap_t pmap, unsigned int va, unsigned int pa, int prot) {
	unsigned int* leaf;
	unsigned int  bi;
	unsigned int  desc;
	intr_flags_t  flags;

	if(pmap == NULL || pmap == &kernel_pmap) return -1;
	if(!pmap_hw || pmap->root == NULL) return -1;

	va = va & ~PMAP_PAGE_MASK;
	pa = pa & ~PMAP_PAGE_MASK;
	bi = PMAP_B_INDEX(va);

	desc = ((pa & 0xffffff00U) | PMMU_DESC_M | PMMU_DESC_U | PMMU_DT_PAGE);
	if(!(prot & VM_PROT_WRITE)) desc |= PMMU_DESC_WP;

	flags = _intr_save();
	leaf  = pmap_leaf(pmap, va, 1);
	if(leaf == NULL) {
		_intr_restore(flags);
		return -1;
	}

	leaf[bi] = desc;
	if(pmap == active_pmap) pmap_pmmu_flush();
	_intr_restore(flags);

	return 0;
}

void pmap_remove(pmap_t pmap, unsigned int va) {
	unsigned int* leaf;
	unsigned int  bi;
	intr_flags_t  flags;

	if(pmap == NULL || pmap == &kernel_pmap) return;
	if(!pmap_hw || pmap->root == NULL) return;

	va = va & ~PMAP_PAGE_MASK;
	bi = PMAP_B_INDEX(va);

	flags = _intr_save();
	leaf  = pmap_leaf(pmap, va, 0);
	if(leaf != NULL) {
		leaf[bi] = 0;
		if(pmap == active_pmap) pmap_pmmu_flush();
	}
	_intr_restore(flags);
}

int pmap_protect(pmap_t pmap, unsigned int va, int prot) {
	unsigned int* leaf;
	unsigned int  bi;
	unsigned int  desc;
	intr_flags_t  flags;

	if(pmap == NULL || pmap == &kernel_pmap) return -1;
	if(!pmap_hw || pmap->root == NULL) return -1;

	va = va & ~PMAP_PAGE_MASK;
	bi = PMAP_B_INDEX(va);

	flags = _intr_save();
	leaf  = pmap_leaf(pmap, va, 0);
	if(leaf == NULL) {
		_intr_restore(flags);
		return -1;
	}

	desc = leaf[bi];
	if((desc & PMMU_DT_MASK) != PMMU_DT_PAGE) {
		_intr_restore(flags);
		return -1;
	}

	if(prot & VM_PROT_WRITE) desc &= ~PMMU_DESC_WP;
	else
		desc |= PMMU_DESC_WP;

	leaf[bi] = desc;
	if(pmap == active_pmap) pmap_pmmu_flush();
	_intr_restore(flags);

	return 0;
}

int pmap_extract(pmap_t pmap, unsigned int va, unsigned int* pap) {
	unsigned int* leaf;
	unsigned int  bi;
	unsigned int  desc;
	intr_flags_t  flags;

	if(pmap == NULL || pap == NULL) return -1;
	if(!pmap_hw || pmap->root == NULL) return -1;

	va = va & ~PMAP_PAGE_MASK;
	bi = PMAP_B_INDEX(va);

	flags = _intr_save();
	leaf  = pmap_leaf(pmap, va, 0);
	if(leaf == NULL) {
		_intr_restore(flags);
		return -1;
	}

	desc = leaf[bi];
	if((desc & PMMU_DT_MASK) != PMMU_DT_PAGE) {
		_intr_restore(flags);
		return -1;
	}

	*pap = (desc & 0xffffff00U) | (va & PMAP_PAGE_MASK);
	_intr_restore(flags);

	return 0;
}

int pmap_clear_referenced(pmap_t pmap, unsigned int va) {
	unsigned int* leaf;
	unsigned int  bi;
	unsigned int  desc;
	int	      ref;
	intr_flags_t  flags;

	if(pmap == NULL || pmap == &kernel_pmap) return 0;
	if(!pmap_hw || pmap->root == NULL) return 0;

	va    = va & ~PMAP_PAGE_MASK;
	bi    = PMAP_B_INDEX(va);
	flags = _intr_save();
	leaf  = pmap_leaf(pmap, va, 0);
	if(leaf == NULL) {
		_intr_restore(flags);
		return 0;
	}
	desc = leaf[bi];
	if((desc & PMMU_DT_MASK) != PMMU_DT_PAGE) {
		_intr_restore(flags);
		return 0;
	}
	ref = (desc & PMMU_DESC_U) != 0;
	if(ref) {
		leaf[bi] = desc & ~PMMU_DESC_U;
		if(pmap == active_pmap) pmap_pmmu_flush();
	}
	_intr_restore(flags);
	return ref;
}
