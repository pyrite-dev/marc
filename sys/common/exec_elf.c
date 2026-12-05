#include <sys/exec.h>
#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/types.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

struct elf32_ehdr {
	unsigned char  ident[16];
	unsigned short type;
	unsigned short machine;
	unsigned int   version;
	unsigned int   entry;
	unsigned int   phoff;
	unsigned int   shoff;
	unsigned int   flags;
	unsigned short ehsize;
	unsigned short phentsize;
	unsigned short phnum;
	unsigned short shentsize;
	unsigned short shnum;
	unsigned short shstrndx;
} __packed;

struct elf32_shdr {
	unsigned int name;
	unsigned int type;
	unsigned int flags;
	unsigned int addr;
	unsigned int offset;
	unsigned int size;
	unsigned int link;
	unsigned int info;
	unsigned int align;
	unsigned int entsize;
} __packed;

struct elf32_sym {
	unsigned int   name;
	unsigned int   value;
	unsigned int   size;
	unsigned char  info;
	unsigned char  other;
	unsigned short shndx;
} __packed;

struct elf32_rel {
	unsigned int offset;
	unsigned int info;
} __packed;

struct elf32_rela {
	unsigned int offset;
	unsigned int info;
	int	     addend;
} __packed;

#define ELF_ET_REL	 1
#define ELF_SHT_PROGBITS 1
#define ELF_SHT_SYMTAB	 2
#define ELF_SHT_RELA	 4
#define ELF_SHT_NOBITS	 8
#define ELF_SHT_REL	 9
#define ELF_SHF_ALLOC	 0x2
#define ELF_SHN_UNDEF	 0
#define ELF_SHN_ABS	 0xfff1
#define ELF_SHN_COMMON	 0xfff2
#define ELF_MAX_SECTIONS 32
#ifdef __LITTLE_ENDIAN__
#define ELF_ENDIAN 1
#else
#define ELF_ENDIAN 2
#endif

int exec_elf_load(struct exec_ctx* ctx) {
	struct elf32_ehdr* hdr;
	struct elf32_shdr* shdrs;
	struct elf32_sym*  syms;
	paddr_t*	   symaddr;
	unsigned int*	   secofs;
	unsigned int	   base_addr;
	unsigned int	   top;
	unsigned int	   cend;
	unsigned int	   nsyms;
	int		   symtab;
	unsigned int	   i;
	int		   error;

	syms	= NULL;
	symaddr = NULL;
	secofs	= NULL;
	hdr	= NULL;
	shdrs	= NULL;

	hdr = malloc(sizeof(*hdr));
	if(hdr == NULL) {
		error = -ENOMEM;
		goto out;
	}

	error = exec_read(ctx, 0, hdr, sizeof(*hdr));
	if(error == -EIO) {
		error = -ENOEXEC;
		goto out;
	}
	if(error != 0) goto out;
	if(hdr->ident[0] != 0x7f || hdr->ident[1] != 'E' || hdr->ident[2] != 'L' || hdr->ident[3] != 'F') {
		error = -ENOEXEC;
		goto out;
	}
	if(hdr->ident[4] != 1 || hdr->ident[5] != ELF_ENDIAN) {
		error = -ENOEXEC;
		goto out;
	}
	if(hdr->type != ELF_ET_REL) {
		error = -ENOEXEC;
		goto out;
	}
	if(hdr->machine != _exec_elf_machine) {
		error = -ENOEXEC;
		goto out;
	}
	if(hdr->shnum == 0 || hdr->shnum > ELF_MAX_SECTIONS) {
		error = -ENOEXEC;
		goto out;
	}
	if(hdr->shentsize != sizeof(struct elf32_shdr)) {
		error = -ENOEXEC;
		goto out;
	}

	shdrs = malloc(sizeof(*shdrs) * hdr->shnum);
	if(shdrs == NULL) {
		error = -ENOMEM;
		goto out;
	}

	error = exec_read(ctx, (off_t)hdr->shoff, shdrs, sizeof(*shdrs) * hdr->shnum);
	if(error != 0) goto out;

	/* the span covers the allocated sections */
	base_addr = 0xffffffff;

	for(i = 0; i < hdr->shnum; i++) {
		if((shdrs[i].flags & ELF_SHF_ALLOC) == 0) continue;
		if(shdrs[i].addr < base_addr) base_addr = shdrs[i].addr;
	}

	if(base_addr == 0xffffffff) {
		error = -ENOEXEC;
		goto out;
	}

	secofs = malloc(sizeof(*secofs) * hdr->shnum);
	if(secofs == NULL) {
		error = -ENOMEM;
		goto out;
	}

	for(i = 0; i < hdr->shnum; i++) secofs[i] = 0xffffffff;

	top = 0;

	for(;;) {
		unsigned int best;

		best = 0xffffffff;

		for(i = 0; i < hdr->shnum; i++) {
			if((shdrs[i].flags & ELF_SHF_ALLOC) == 0) continue;
			if(secofs[i] != 0xffffffff) continue;
			if(best == 0xffffffff || shdrs[i].addr < shdrs[best].addr) best = i;
		}

		if(best == 0xffffffff) break;

		i = best;

		if(shdrs[i].addr - base_addr > top) top = shdrs[i].addr - base_addr;
		if(shdrs[i].align > 1) top = (top + shdrs[i].align - 1) & ~(shdrs[i].align - 1);

		secofs[i] = top;
		top += shdrs[i].size;
	}

	if(top == 0) {
		error = -ENOEXEC;
		goto out;
	}

	symtab = -1;

	for(i = 0; i < hdr->shnum; i++) {
		if(shdrs[i].type == ELF_SHT_SYMTAB) symtab = (int)i;
	}

	if(symtab < 0 || shdrs[symtab].entsize != sizeof(struct elf32_sym)) {
		error = -ENOEXEC;
		goto out;
	}

	nsyms = shdrs[symtab].size / sizeof(struct elf32_sym);
	syms  = malloc(sizeof(*syms) * nsyms);
	if(syms == NULL) {
		error = -ENOMEM;
		goto out;
	}

	error = exec_read(ctx, (off_t)shdrs[symtab].offset, syms, sizeof(*syms) * nsyms);
	if(error != 0) goto out;

	cend = top;

	for(i = 0; i < nsyms; i++) {
		if(syms[i].shndx != ELF_SHN_COMMON) continue;
		if(syms[i].value > 1) cend = (cend + syms[i].value - 1) & ~(syms[i].value - 1);
		cend += syms[i].size;
	}

	error = exec_region(ctx, cend);
	if(error != 0) goto out;

	/* copy .data */
	for(i = 0; i < hdr->shnum; i++) {
		if((shdrs[i].flags & ELF_SHF_ALLOC) == 0) continue;
		if(shdrs[i].type != ELF_SHT_PROGBITS) continue;
		if(shdrs[i].size == 0) continue;

		error = exec_read(ctx, (off_t)shdrs[i].offset, (char*)ctx->base + secofs[i], shdrs[i].size);
		if(error != 0) goto out;
	}

	symaddr = malloc(sizeof(*symaddr) * nsyms);
	if(symaddr == NULL) {
		error = -ENOMEM;
		goto out;
	}

	cend = top;

	for(i = 0; i < nsyms; i++) {
		if(syms[i].shndx == ELF_SHN_UNDEF) {
			symaddr[i] = 0;
		} else if(syms[i].shndx == ELF_SHN_ABS) {
			symaddr[i] = syms[i].value;
		} else if(syms[i].shndx == ELF_SHN_COMMON) {
			if(syms[i].value > 1) cend = (cend + syms[i].value - 1) & ~(syms[i].value - 1);
			symaddr[i] = (paddr_t)ctx->base + cend;
			cend += syms[i].size;
		} else if(syms[i].shndx < hdr->shnum) {
			symaddr[i] = (paddr_t)ctx->base + secofs[syms[i].shndx] + syms[i].value;
		} else {
			error = -ENOEXEC;
			goto out;
		}
	}

	{
		struct elf32_shdr* strtab = &shdrs[shdrs[symtab].link];
		char*		   names;

		names = malloc(strtab->size);
		if(names == NULL) {
			error = -ENOMEM;
			goto out;
		}

		error = exec_read(ctx, (off_t)strtab->offset, names, strtab->size);
		if(error != 0) {
			free(names);
			goto out;
		}

		for(i = 0; i < nsyms; i++) {
			if(syms[i].name == 0 || syms[i].shndx == ELF_SHN_UNDEF) continue;
			if(syms[i].name + 7 > strtab->size) continue;
			if(memcmp(names + syms[i].name, "_start", 7) != 0) continue;

			ctx->entry = (void*)symaddr[i];
			break;
		}

		free(names);
	}

	if(ctx->entry == NULL) {
		error = -ENOEXEC;
		goto out;
	}

	for(i = 0; i < hdr->shnum; i++) {
		unsigned char* table;
		unsigned int   nrel;
		unsigned int   r;
		int	       rela;

		rela = shdrs[i].type == ELF_SHT_RELA;
		if(!rela && shdrs[i].type != ELF_SHT_REL) continue;
		if(shdrs[i].link != (unsigned int)symtab) continue;
		if(shdrs[i].entsize != (rela ? sizeof(struct elf32_rela) : sizeof(struct elf32_rel))) continue;
		if((shdrs[shdrs[i].info].flags & ELF_SHF_ALLOC) == 0) continue;

		nrel  = shdrs[i].size / shdrs[i].entsize;
		table = malloc(shdrs[i].size);
		if(table == NULL) {
			error = -ENOMEM;
			goto out;
		}

		error = exec_read(ctx, (off_t)shdrs[i].offset, table, shdrs[i].size);
		if(error == 0) {
			for(r = 0; r < nrel; r++) {
				unsigned int offset;
				unsigned int info;
				paddr_t	     addend = 0;
				unsigned int sym;
				paddr_t	     linked;
				paddr_t	     bias;
				paddr_t	     P;

				if(rela) {
					struct elf32_rela* rel = &((struct elf32_rela*)table)[r];

					offset = rel->offset;
					info   = rel->info;
					addend = rel->addend;
				} else {
					struct elf32_rel* rel = &((struct elf32_rel*)table)[r];

					offset = rel->offset;
					info   = rel->info;
				}

				sym = info >> 8;

				if(sym >= nsyms || syms[sym].shndx == ELF_SHN_UNDEF) {
					error = -ENOEXEC;
					break;
				}

				if(syms[sym].shndx == ELF_SHN_COMMON) {
					linked = 0;
				} else if(syms[sym].shndx == ELF_SHN_ABS) {
					linked = syms[sym].value;
				} else {
					linked = shdrs[syms[sym].shndx].addr + syms[sym].value;
				}

				bias = symaddr[sym] - linked;

				P = (paddr_t)ctx->base + secofs[shdrs[i].info] + offset;
				if(P + 4 > (paddr_t)ctx->base + ctx->span) {
					error = -ENOEXEC;
					break;
				}

				{
					paddr_t Seff;

					/* for a section symbol, ld -r has already
					   folded the symbol value into the in-place
					   addend; do not count it twice */
					Seff = symaddr[sym];
					if((syms[sym].info & 0xf) == 3) Seff -= syms[sym].value;

					error = _exec_elf_reloc(info & 0xff, (unsigned int*)P, bias, P, Seff, addend, rela);
				}
				if(error != 0) break;
			}
		}

		free(table);
		if(error != 0) goto out;
	}

	error = 0;

out:
	free(secofs);
	free(symaddr);
	free(syms);
	free(shdrs);
	free(hdr);
	return error;
}
