#include "ldso.h"
#include "ldso_arch.h"

#define R_NONE	   0
#define R_32	   1
#define R_PC32	   2
#define R_PLT32	   4
#define R_GLOB_DAT 6
#define R_JMP_SLOT 7
#define R_RELATIVE 8

int ldso_self_reloc(void* base) {
	struct elf32_ehdr* eh = (struct elf32_ehdr*)base;
	struct elf32_phdr* ph;
	struct elf32_dyn*  dyn	  = 0;
	unsigned int	   rela	  = 0;
	unsigned int	   relasz = 0;
	unsigned int	   rel	  = 0;
	unsigned int	   relsz  = 0;
	unsigned int	   i;

	if(eh->ident[0] != 0x7f || eh->ident[1] != 'E' || eh->ident[2] != 'L' || eh->ident[3] != 'F') return -1;
	if(eh->ident[4] != 1 || eh->ident[5] != ELF_ENDIAN) return -1;
	if(eh->type != ELF_ET_DYN || eh->machine != LDSO_MACHINE) return -1;
	if(eh->phnum == 0 || eh->phnum > LDSO_MAX_PHDR || eh->phoff == 0) return -1;
	if(eh->phentsize != sizeof(struct elf32_phdr)) return -1;

	ph = (struct elf32_phdr*)((char*)base + eh->phoff);

	for(i = 0; i < eh->phnum; i++) {
		if(ph[i].type == ELF_PT_DYNAMIC) {
			dyn = (struct elf32_dyn*)((char*)base + ph[i].vaddr);
			break;
		}
	}
	if(dyn == 0) return -1;

	for(i = 0; dyn[i].tag != DT_NULL; i++) {
		switch(dyn[i].tag) {
		case DT_REL:
			rel = dyn[i].un.ptr;
			break;
		case DT_RELSZ:
			relsz = dyn[i].un.val;
			break;
		case DT_RELA:
			rela = dyn[i].un.ptr;
			break;
		case DT_RELASZ:
			relasz = dyn[i].un.val;
			break;
		}
	}

	if(rela != 0 && relasz != 0) {
		struct elf32_rela* r = (struct elf32_rela*)((char*)base + rela);

		while((char*)r < (char*)base + rela + relasz) {
			if(ELF32_R_TYPE(r->info) != R_RELATIVE) return -1;
			ldso_put32((char*)base + r->offset, (unsigned int)base + (unsigned int)r->addend);
			r++;
		}
	}
	if(rel != 0 && relsz != 0) {
		struct elf32_rel* r = (struct elf32_rel*)((char*)base + rel);

		while((char*)r < (char*)base + rel + relsz) {
			if(ELF32_R_TYPE(r->info) != R_RELATIVE) return -1;
			ldso_put32((char*)base + r->offset, ldso_get32((char*)base + r->offset) + (unsigned int)base);
			r++;
		}
	}

	return 0;
}

int ldso_apply_reloc(unsigned int type, unsigned int* where, unsigned int base, unsigned int P, unsigned int S, int addend, int rela) {
	switch(type) {
	case R_NONE:
		return 0;
	case R_RELATIVE:
		if(rela)
			ldso_put32(where, base + (unsigned int)addend);
		else
			ldso_put32(where, ldso_get32(where) + base);
		return 0;
	case R_32:
		if(rela)
			ldso_put32(where, S + (unsigned int)addend);
		else
			ldso_put32(where, ldso_get32(where) + S);
		return 0;
	case R_PC32:
	case R_PLT32:
		if(rela)
			ldso_put32(where, S + (unsigned int)addend - P);
		else
			ldso_put32(where, ldso_get32(where) + S - P);
		return 0;
	case R_GLOB_DAT:
	case R_JMP_SLOT:
		ldso_put32(where, S);
		return 0;
	default:
		return -1;
	}
}
