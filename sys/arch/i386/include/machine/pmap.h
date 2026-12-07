#ifndef __MACHINE_PMAP_H__
#define __MACHINE_PMAP_H__

/* TODO */

typedef struct pmap* pmap_t;

struct pmap {
	unsigned int reserved;
};

pmap_t pmap_kernel(void);

void pmap_bootstrap(void);

pmap_t pmap_create(void);
void   pmap_destroy(pmap_t pmap);

void pmap_activate(pmap_t pmap);

#endif
