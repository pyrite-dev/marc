#include <machine/pmap.h>
#include <sys/vm.h>

#include <stddef.h>

/* TODO */

static struct pmap kernel_pmap;

pmap_t pmap_kernel(void) {
	return &kernel_pmap;
}

void pmap_ref(pmap_t pmap) {
}

void pmap_bootstrap(void) {
}

pmap_t pmap_create(void) {
	return pmap_kernel();
}

void pmap_destroy(pmap_t pmap) {
}

void pmap_activate(pmap_t pmap) {
}

int pmap_map_user(pmap_t pmap, const void* addr, size_t size) {
	return 0;
}

void pmap_unmap_user(pmap_t pmap, const void* addr, size_t size) {
}

int pmap_user_ok(pmap_t pmap, const void* addr, size_t size, int write) {
	return 1;
}

int pmap_mmu_present(void) {
	return 0;
}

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
