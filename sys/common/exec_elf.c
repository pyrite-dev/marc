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

struct elf32_phdr {
	unsigned int type;
	unsigned int offset;
	unsigned int vaddr;
	unsigned int paddr;
	unsigned int filesz;
	unsigned int memsz;
	unsigned int flags;
	unsigned int align;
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

#define ELF_ET_EXEC	 2
#define ELF_PT_LOAD	 1
#define ELF_SHT_SYMTAB	 2
#define ELF_SHT_RELA	 4
#define ELF_SHT_REL	 9
#define ELF_SHF_ALLOC	 0x2
#define ELF_SHN_UNDEF	 0
#define ELF_SHN_ABS	 0xfff1
#define ELF_SHN_COMMON	 0xfff2
#define ELF_MAX_PHNUM	 32
#define ELF_MAX_SECTIONS 64
#ifdef __LITTLE_ENDIAN__
#define ELF_ENDIAN 1
#else
#define ELF_ENDIAN 2
#endif

int exec_elf_load(struct exec_ctx* ctx) {
	struct elf32_ehdr  hdr;
	struct elf32_phdr* phdrs;
	struct elf32_shdr* shdrs;
	struct elf32_sym*  syms;
	paddr_t*	   symaddr;
	unsigned int	   span;
	unsigned int	   nsyms;
	unsigned int	   i;
	int		   symtab;
	int		   error;

	phdrs	= NULL;
	shdrs	= NULL;
	syms	= NULL;
	symaddr = NULL;

	error = exec_read(ctx, 0, &hdr, sizeof(hdr));
	if(error == -EIO) return -ENOEXEC;
	if(error != 0) return error;
	if(hdr.ident[0] != 0x7f || hdr.ident[1] != 'E' || hdr.ident[2] != 'L' || hdr.ident[3] != 'F') {
		return -ENOEXEC;
	}
	if(hdr.ident[4] != 1 || hdr.ident[5] != ELF_ENDIAN) {
		return -ENOEXEC;
	}
	if(hdr.type != ELF_ET_EXEC) {
		return -ENOEXEC;
	}
	if(hdr.machine != _exec_elf_machine) {
		return -ENOEXEC;
	}
	if(hdr.phnum == 0 || hdr.phnum > ELF_MAX_PHNUM || hdr.phoff == 0) {
		return -ENOEXEC;
	}
	if(hdr.phentsize != sizeof(struct elf32_phdr)) {
		return -ENOEXEC;
	}

	phdrs = malloc(sizeof(*phdrs) * hdr.phnum);
	if(phdrs == NULL) return -ENOMEM;

	error = exec_read(ctx, (off_t)hdr.phoff, phdrs, sizeof(*phdrs) * hdr.phnum);
	if(error != 0) goto out;

	span = 0;

	for(i = 0; i < hdr.phnum; i++) {
		unsigned int end;

		if(phdrs[i].type != ELF_PT_LOAD) continue;
		if(phdrs[i].memsz < phdrs[i].filesz) {
			error = -ENOEXEC;
			goto out;
		}

		end = phdrs[i].vaddr + phdrs[i].memsz;
		if(end < phdrs[i].vaddr) {
			error = -ENOEXEC;
			goto out;
		}
		if(end > span) span = end;
	}

	if(span == 0 || hdr.entry >= span) {
		error = -ENOEXEC;
		goto out;
	}

	error = exec_region(ctx, span);
	if(error != 0) goto out;

	for(i = 0; i < hdr.phnum; i++) {
		if(phdrs[i].type != ELF_PT_LOAD || phdrs[i].filesz == 0) continue;

		error = exec_read(ctx, (off_t)phdrs[i].offset, (char*)ctx->base + phdrs[i].vaddr, phdrs[i].filesz);
		if(error != 0) goto out;
	}

	ctx->entry = (void*)((paddr_t)ctx->base + hdr.entry);

	if(hdr.shnum == 0) {
		error = 0;
		goto out;
	}

	if(hdr.shnum > ELF_MAX_SECTIONS || hdr.shoff == 0) {
		error = -ENOEXEC;
		goto out;
	}
	if(hdr.shentsize != sizeof(struct elf32_shdr)) {
		error = -ENOEXEC;
		goto out;
	}

	shdrs = malloc(sizeof(*shdrs) * hdr.shnum);
	if(shdrs == NULL) {
		error = -ENOMEM;
		goto out;
	}

	error = exec_read(ctx, (off_t)hdr.shoff, shdrs, sizeof(*shdrs) * hdr.shnum);
	if(error != 0) goto out;

	symtab = -1;

	for(i = 0; i < hdr.shnum; i++) {
		if(shdrs[i].type == ELF_SHT_SYMTAB) {
			symtab = (int)i;
			break;
		}
	}

	if(symtab < 0 || shdrs[symtab].entsize != sizeof(struct elf32_sym)) {
		error = -ENOEXEC;
		goto out;
	}

	nsyms = shdrs[symtab].size / sizeof(struct elf32_sym);

	if(nsyms == 0) {
		error = 0;
		goto out;
	}

	syms = malloc(sizeof(*syms) * nsyms);
	if(syms == NULL) {
		error = -ENOMEM;
		goto out;
	}

	error = exec_read(ctx, (off_t)shdrs[symtab].offset, syms, sizeof(*syms) * nsyms);
	if(error != 0) goto out;

	symaddr = malloc(sizeof(*symaddr) * nsyms);
	if(symaddr == NULL) {
		error = -ENOMEM;
		goto out;
	}

	for(i = 0; i < nsyms; i++) {
		if(syms[i].shndx == ELF_SHN_UNDEF) {
			symaddr[i] = 0;
		} else if(syms[i].shndx == ELF_SHN_ABS) {
			symaddr[i] = syms[i].value;
		} else if(syms[i].shndx == ELF_SHN_COMMON) {
			error = -ENOEXEC;
			goto out;
		} else if(syms[i].shndx < hdr.shnum) {
			symaddr[i] = (paddr_t)ctx->base + syms[i].value;
		} else {
			error = -ENOEXEC;
			goto out;
		}
	}

	for(i = 0; i < hdr.shnum; i++) {
		unsigned char* table;
		unsigned int   target;
		unsigned int   nrel;
		unsigned int   r;
		int	       rela;

		rela = shdrs[i].type == ELF_SHT_RELA;
		if(!rela && shdrs[i].type != ELF_SHT_REL) continue;
		if(shdrs[i].link != (unsigned int)symtab) continue;
		if(shdrs[i].entsize != (rela ? sizeof(struct elf32_rela) : sizeof(struct elf32_rel))) continue;

		target = shdrs[i].info;
		if(target >= hdr.shnum) continue;
		if((shdrs[target].flags & ELF_SHF_ALLOC) == 0) continue;
		if(shdrs[i].size == 0) continue;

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

				linked = syms[sym].value;
				bias   = symaddr[sym] - linked;

				P = (paddr_t)ctx->base + offset;
				if(P + 4 > (paddr_t)ctx->base + ctx->span) {
					error = -ENOEXEC;
					break;
				}

				error = _exec_elf_reloc(info & 0xff, (unsigned int*)P, bias, P, symaddr[sym], addend, rela);
				if(error != 0) {
					break;
				}
			}
		}

		free(table);
		if(error != 0) goto out;
	}

	error = 0;

out:
	free(symaddr);
	free(syms);
	free(shdrs);
	free(phdrs);
	return error;
}
