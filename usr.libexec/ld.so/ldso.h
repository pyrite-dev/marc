#ifndef __LDSO_H__
#define __LDSO_H__

#include <sys/elf.h>

#define LDSO_MAX_PHDR 32

int	     ldso_self_reloc(void* base);
int	     ldso_apply_reloc(unsigned int type, unsigned int* where, unsigned int base, unsigned int P, unsigned int S, int addend, int rela);
void	     ldso_put32(void* ptr, unsigned int value);
unsigned int ldso_get32(const void* ptr);

#endif
