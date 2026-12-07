#include <machine/pmap.h>

#include <stddef.h>

/* TODO */

static struct pmap kernel_pmap;

pmap_t pmap_kernel(void) {
	return &kernel_pmap;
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
