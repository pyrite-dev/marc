#include <machine/pmap.h>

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
