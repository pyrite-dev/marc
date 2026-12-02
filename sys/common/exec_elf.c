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

#define ELF_ET_REL	 1
#define ELF_SHT_PROGBITS 1
#define ELF_SHT_SYMTAB	 2
#define ELF_SHT_NOBITS	 8
#define ELF_SHT_REL	 9
#define ELF_SHF_ALLOC	 0x2
#define ELF_SHN_UNDEF	 0
#define ELF_SHN_ABS	 0xfff1
#define ELF_SHN_COMMON	 0xfff2
#define ELF_MAX_SECTIONS 32

int exec_elf_load(struct exec_ctx* ctx) {
	struct elf32_ehdr  hdr;
	struct elf32_shdr* shdrs;
	struct elf32_sym*  syms;
	unsigned int*	   symaddr;
	unsigned int	   base_addr;
	unsigned int	   top;
	unsigned int	   delta;
	unsigned int	   nsyms;
	int		   symtab;
	unsigned int	   i;
	int		   error;

	syms	= NULL;
	symaddr = NULL;

	error = exec_read(ctx, 0, &hdr, sizeof(hdr));
	if(error == -EIO) return -ENOEXEC;
	if(error != 0) return error;
	if(hdr.ident[0] != 0x7f || hdr.ident[1] != 'E' || hdr.ident[2] != 'L' || hdr.ident[3] != 'F') return -ENOEXEC;
	if(hdr.ident[4] != 1 || hdr.ident[5] != 1) return -ENOEXEC;
	if(hdr.type != ELF_ET_REL) return -ENOEXEC;
	if(hdr.machine != _exec_elf_machine) return -ENOEXEC;
	if(hdr.shnum == 0 || hdr.shnum > ELF_MAX_SECTIONS) return -ENOEXEC;
	if(hdr.shentsize != sizeof(struct elf32_shdr)) return -ENOEXEC;

	shdrs = malloc(sizeof(*shdrs) * hdr.shnum);
	if(shdrs == NULL) return -ENOMEM;

	error = exec_read(ctx, (off_t)hdr.shoff, shdrs, sizeof(*shdrs) * hdr.shnum);
	if(error != 0) goto out;

	/* the span covers the allocated sections */
	base_addr = 0xffffffff;
	top	  = 0;

	for(i = 0; i < hdr.shnum; i++) {
		if((shdrs[i].flags & ELF_SHF_ALLOC) == 0) continue;
		if(shdrs[i].addr < base_addr) base_addr = shdrs[i].addr;
		if(shdrs[i].addr + shdrs[i].size > top) top = shdrs[i].addr + shdrs[i].size;
	}

	if(top <= base_addr) {
		error = -ENOEXEC;
		goto out;
	}

	symtab = -1;

	for(i = 0; i < hdr.shnum; i++) {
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

	for(i = 0; i < nsyms; i++) {
		if(syms[i].shndx != ELF_SHN_COMMON) continue;
		if(syms[i].value > 1) top = (top + syms[i].value - 1) & ~(syms[i].value - 1);
		top += syms[i].size;
	}

	error = exec_region(ctx, top - base_addr);
	if(error != 0) goto out;

	delta = (unsigned int)ctx->base - base_addr;

	/* copy .data */
	for(i = 0; i < hdr.shnum; i++) {
		if((shdrs[i].flags & ELF_SHF_ALLOC) == 0) continue;
		if(shdrs[i].type != ELF_SHT_PROGBITS) continue;
		if(shdrs[i].size == 0) continue;

		error = exec_read(ctx, (off_t)shdrs[i].offset, (char*)ctx->base + (shdrs[i].addr - base_addr), shdrs[i].size);
		if(error != 0) goto out;
	}

	symaddr = malloc(sizeof(*symaddr) * nsyms);
	if(symaddr == NULL) {
		error = -ENOMEM;
		goto out;
	}

	top = base_addr;

	for(i = 0; i < hdr.shnum; i++) {
		if((shdrs[i].flags & ELF_SHF_ALLOC) == 0) continue;
		if(shdrs[i].addr + shdrs[i].size > top) top = shdrs[i].addr + shdrs[i].size;
	}

	for(i = 0; i < nsyms; i++) {
		if(syms[i].shndx == ELF_SHN_UNDEF) {
			symaddr[i] = 0;
		} else if(syms[i].shndx == ELF_SHN_ABS) {
			symaddr[i] = syms[i].value + delta;
		} else if(syms[i].shndx == ELF_SHN_COMMON) {
			if(syms[i].value > 1) top = (top + syms[i].value - 1) & ~(syms[i].value - 1);
			symaddr[i] = (unsigned int)ctx->base + (top - base_addr);
			top += syms[i].size;
		} else if(syms[i].shndx < hdr.shnum) {
			symaddr[i] = (unsigned int)ctx->base + (shdrs[syms[i].shndx].addr - base_addr) + syms[i].value;
		} else {
			error = -ENOEXEC;
			goto out;
		}
	}

	{
		struct elf32_shdr* strtab = &shdrs[shdrs[symtab].link];

		for(i = 0; i < nsyms; i++) {
			char buf[8];

			if(syms[i].name == 0 || syms[i].shndx == ELF_SHN_UNDEF) continue;

			error = exec_read(ctx, (off_t)(strtab->offset + syms[i].name), buf, 7);
			if(error != 0) goto out;
			if(memcmp(buf, "_start", 7) != 0) continue;

			ctx->entry = (void*)symaddr[i];
			break;
		}
	}

	if(ctx->entry == NULL) {
		error = -ENOEXEC;
		goto out;
	}

	for(i = 0; i < hdr.shnum; i++) {
		struct elf32_rel* rel;
		unsigned int	  nrel;
		unsigned int	  r;

		if(shdrs[i].type != ELF_SHT_REL) continue;
		if(shdrs[i].link != (unsigned int)symtab) continue;
		if(shdrs[i].entsize != sizeof(struct elf32_rel)) continue;

		nrel = shdrs[i].size / sizeof(struct elf32_rel);
		rel  = malloc(sizeof(*rel) * nrel);
		if(rel == NULL) {
			error = -ENOMEM;
			goto out;
		}

		error = exec_read(ctx, (off_t)shdrs[i].offset, rel, sizeof(*rel) * nrel);
		if(error == 0) {
			for(r = 0; r < nrel; r++) {
				unsigned int sym = rel[r].info >> 8;
				unsigned int bias;
				unsigned int P;

				if(sym >= nsyms || syms[sym].shndx == ELF_SHN_UNDEF) {
					error = -ENOEXEC;
					break;
				}

				bias = delta;
				if(syms[sym].shndx == ELF_SHN_COMMON) bias = symaddr[sym];

				P = (unsigned int)ctx->base + (shdrs[shdrs[i].info].addr - base_addr) + rel[r].offset;
				if(P + 4 > (unsigned int)ctx->base + ctx->span) {
					error = -ENOEXEC;
					break;
				}

				error = _exec_elf_reloc(rel[r].info & 0xff, (unsigned int*)P, bias, P);
				if(error != 0) break;
			}
		}

		free(rel);
		if(error != 0) goto out;
	}

	error = 0;

out:
	free(symaddr);
	free(syms);
	free(shdrs);
	return error;
}
