#ifndef __MACHINE_PMAP_H__
#define __MACHINE_PMAP_H__

#include <stddef.h>

typedef struct pmap* pmap_t;

struct pmap {
	int	      refs;
	unsigned int* root; /* M68851 level-A table for this address space */
};

pmap_t pmap_kernel(void);
void   pmap_ref(pmap_t pmap);

void pmap_bootstrap(void);
void pmap_start(void);

int pmap_mmu_present(void);

pmap_t pmap_create(void);
void   pmap_destroy(pmap_t pmap);

void pmap_activate(pmap_t pmap);

int  pmap_map_kernel(unsigned int addr, size_t size);
int  pmap_map_user(pmap_t pmap, const void* addr, size_t size);
void pmap_unmap_user(pmap_t pmap, const void* addr, size_t size);
int  pmap_user_ok(pmap_t pmap, const void* addr, size_t size, int write);

int  pmap_enter(pmap_t pmap, unsigned int va, unsigned int pa, int prot);
void pmap_remove(pmap_t pmap, unsigned int va);
int  pmap_protect(pmap_t pmap, unsigned int va, int prot);
int  pmap_extract(pmap_t pmap, unsigned int va, unsigned int* pap);
int  pmap_clear_referenced(pmap_t pmap, unsigned int va);

#endif
