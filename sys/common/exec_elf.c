#include <sys/exec.h>
#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/file.h>
#include <sys/types.h>
#include <sys/uio.h>
#include <sys/vfs.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include <sys/elf.h>
#include <sys/vm.h>

#define ELF_MAX_SECTIONS 64

static int exec_elf_reloc_at(struct exec_ctx* ctx, unsigned int type, paddr_t P, paddr_t bias, paddr_t S, paddr_t addend, int rela) {
	unsigned int   word;
	unsigned char* p;
	int	       i;
	int	       error;

	p = (unsigned char*)&word;
	for(i = 0; i < 4; i++) {
		unsigned char* q = (unsigned char*)exec_ptr(ctx, (void*)(P + i));
		if(q == NULL) return -ENOMEM;
		p[i] = *q;
	}
	error = _exec_elf_reloc(type, &word, bias, P, S, addend, rela);
	if(error != 0) return error;
	for(i = 0; i < 4; i++) {
		unsigned char* q = (unsigned char*)exec_ptr(ctx, (void*)(P + i));
		if(q == NULL) return -ENOMEM;
		*q = p[i];
	}
	return 0;
}

#ifdef EXEC_ELF_REL

#define ELF_CHUNK 4096

static paddr_t rel_symaddr(struct exec_ctx* ctx, const unsigned int* secofs, const struct elf32_sym* sym) {
	if(sym->shndx == ELF_SHN_UNDEF) return 0;
	if(sym->shndx == ELF_SHN_ABS) return sym->value;
	if(sym->shndx == ELF_SHN_COMMON) return sym->size;
	return (paddr_t)ctx->base + secofs[sym->shndx] + sym->value;
}

int exec_elf_load(struct exec_ctx* ctx) {
	struct elf32_ehdr* hdr;
	struct elf32_shdr* shdrs;
	struct elf32_sym*  syms;
	unsigned char*	   chunk;
	unsigned int*	   secofs;
	unsigned int	   base_addr;
	unsigned int	   top;
	unsigned int	   cend;
	unsigned int	   nsyms;
	int		   symtab;
	unsigned int	   i;
	int		   error;

	syms   = NULL;
	chunk  = NULL;
	secofs = NULL;
	hdr    = NULL;
	shdrs  = NULL;

	hdr = vm_malloc_pressure(sizeof(*hdr));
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

	shdrs = vm_malloc_pressure(sizeof(*shdrs) * hdr->shnum);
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

	secofs = vm_malloc_pressure(sizeof(*secofs) * hdr->shnum);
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
	syms  = vm_malloc_pressure(sizeof(*syms) * nsyms);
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

	chunk = vm_malloc_pressure(ELF_CHUNK);
	if(chunk == NULL) {
		error = -ENOMEM;
		goto out;
	}

	cend = top;

	for(i = 0; i < nsyms; i++) {
		if(syms[i].shndx == ELF_SHN_COMMON) {
			unsigned int size = syms[i].size;

			if(syms[i].value > 1) cend = (cend + syms[i].value - 1) & ~(syms[i].value - 1);
			syms[i].size = (unsigned int)((paddr_t)ctx->base + cend);
			cend += size;
		} else if(syms[i].shndx != ELF_SHN_UNDEF && syms[i].shndx != ELF_SHN_ABS && syms[i].shndx >= hdr->shnum) {
			error = -ENOEXEC;
			goto out;
		}
	}

	{
		struct elf32_shdr* strtab = &shdrs[shdrs[symtab].link];
		unsigned int	   off;

		for(off = 0; off < strtab->size && ctx->entry == NULL; off += ELF_CHUNK - 6) {
			unsigned int len = strtab->size - off;

			if(len > ELF_CHUNK) len = ELF_CHUNK;

			error = exec_read(ctx, (off_t)strtab->offset + off, chunk, len);
			if(error != 0) goto out;

			for(i = 0; i < nsyms; i++) {
				if(syms[i].name == 0 || syms[i].shndx == ELF_SHN_UNDEF) continue;
				if(syms[i].name < off || syms[i].name + 7 > off + len) continue;
				if(syms[i].name + 7 > strtab->size) continue;
				if(memcmp(chunk + syms[i].name - off, "_start", 7) != 0) continue;

				ctx->entry = (void*)rel_symaddr(ctx, secofs, &syms[i]);
				break;
			}
		}
	}

	if(ctx->entry == NULL) {
		error = -ENOEXEC;
		goto out;
	}

	for(i = 0; i < hdr->shnum; i++) {
		unsigned int nrel;
		unsigned int done;
		int	     rela;

		rela = shdrs[i].type == ELF_SHT_RELA;
		if(!rela && shdrs[i].type != ELF_SHT_REL) continue;
		if(shdrs[i].link != (unsigned int)symtab) continue;
		if(shdrs[i].entsize != (rela ? sizeof(struct elf32_rela) : sizeof(struct elf32_rel))) continue;
		if((shdrs[shdrs[i].info].flags & ELF_SHF_ALLOC) == 0) continue;

		nrel = shdrs[i].size / shdrs[i].entsize;

		for(done = 0; done < nrel; done += ELF_CHUNK / shdrs[i].entsize) {
			unsigned int count = nrel - done;
			unsigned int r;

			if(count > ELF_CHUNK / shdrs[i].entsize) count = ELF_CHUNK / shdrs[i].entsize;

			error = exec_read(ctx, (off_t)shdrs[i].offset + done * shdrs[i].entsize, chunk, count * shdrs[i].entsize);
			if(error != 0) break;

			for(r = 0; r < count; r++) {
				unsigned int offset;
				unsigned int info;
				paddr_t	     addend = 0;
				unsigned int sym;
				paddr_t	     linked;
				paddr_t	     bias;
				paddr_t	     P;

				if(rela) {
					struct elf32_rela* rel = &((struct elf32_rela*)chunk)[r];

					offset = rel->offset;
					info   = rel->info;
					addend = rel->addend;
				} else {
					struct elf32_rel* rel = &((struct elf32_rel*)chunk)[r];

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

				bias = rel_symaddr(ctx, secofs, &syms[sym]) - linked;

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
					Seff = rel_symaddr(ctx, secofs, &syms[sym]);
					if((syms[sym].info & 0xf) == 3) Seff -= syms[sym].value;

					error = exec_elf_reloc_at(ctx, info & 0xff, P, bias, Seff, addend, rela);
				}
				if(error != 0) break;
			}
			if(error != 0) break;
		}

		if(error != 0) goto out;
	}

	error = 0;

out:
	free(secofs);
	free(chunk);
	free(syms);
	free(shdrs);
	free(hdr);
	return error;
}

#else

#define ELF_MAX_PHNUM	    32
#define ELF_MAX_INTERP	    128
#define ELF_MAX_INTERP_FILE (4 * 1024 * 1024)

static int elf_span(const struct elf32_phdr* phdrs, unsigned int phnum, unsigned int* span) {
	unsigned int i;
	unsigned int end;
	unsigned int max   = 0;
	unsigned int loads = 0;

	for(i = 0; i < phnum; i++) {
		if(phdrs[i].type != ELF_PT_LOAD) continue;
		if(phdrs[i].filesz > phdrs[i].memsz) return -ENOEXEC;

		end = phdrs[i].vaddr + phdrs[i].memsz;
		if(end < phdrs[i].vaddr) return -ENOEXEC;

		if(end > max) max = end;
		loads++;
	}

	if(loads == 0 || max == 0) return -ENOEXEC;

	*span = max;

	return 0;
}

#if MACHINE_HAS_SHARED_LIBS

static int elf_read_path(const char* path, unsigned char** data, size_t* size, struct vnode** vnodep) {
	struct vnode*  vnode;
	struct stat    stat;
	struct iovec   iov;
	struct uio     uio;
	unsigned char* buffer;
	size_t	       done;
	int	       error;

	error = vfs_lookup(path, &vnode);
	if(error != 0) return -error;

	if(vnode->type != VNODE_REG || vnode->ops == NULL || vnode->ops->read == NULL) {
		vnode_put(vnode);
		return -ENOEXEC;
	}

	error = vnode_stat(vnode, &stat);
	if(error != 0) {
		vnode_put(vnode);
		return -error;
	}

	if(stat.st_size <= 0 || stat.st_size > ELF_MAX_INTERP_FILE) {
		vnode_put(vnode);
		return -ENOEXEC;
	}

	if(!perm_allowed(proc_current(), &stat, PERM_READ, 0)) {
		vnode_put(vnode);
		return -EACCES;
	}

	buffer = vm_malloc_pressure((size_t)stat.st_size);
	if(buffer == NULL) {
		vnode_put(vnode);
		return -ENOMEM;
	}

	done = 0;

	while(done < (size_t)stat.st_size) {
		size_t want = (size_t)stat.st_size - done;

		iov.iov_base = buffer + done;
		iov.iov_len  = want;

		error = uio_init(&uio, &iov, 1, (off_t)done, UIO_READ, UIO_SYSSPACE);
		if(error == 0) error = vnode->ops->read(vnode, &uio);
		if(error != 0 || uio.uio_resid == want) {
			free(buffer);
			vnode_put(vnode);
			return error != 0 ? -error : -EIO;
		}

		done += want - uio.uio_resid;
	}

	if(vnodep != NULL) *vnodep = vnode;
	else
		vnode_put(vnode);

	*data = buffer;
	*size = (size_t)stat.st_size;

	return 0;
}

static int exec_load_seg(struct exec_ctx* ctx, const struct elf32_phdr* phdr, char* base, const unsigned char* file) {
	unsigned int done = 0;

	while(done < phdr->filesz) {
		unsigned int va	   = (unsigned int)base + phdr->vaddr + done;
		unsigned int chunk = phdr->filesz - done;
		int	     clean = 0;
		int	     j;

		for(j = 0; j < ctx->nfile_segs; j++) {
			if(ctx->file_segs[j].va == (unsigned int)base + phdr->vaddr &&
			   ctx->file_segs[j].filesz == phdr->filesz) clean = 1;
		}

		if(clean && (va & VM_PAGE_MASK) == 0 && chunk >= VM_PAGE_SIZE) {
			done += VM_PAGE_SIZE;
			continue;
		}
		if(clean) {
			unsigned int room = VM_PAGE_SIZE - (va & VM_PAGE_MASK);
			if(chunk > room) chunk = room;
		}
		if(file != NULL) {
			int error = exec_write(ctx, (char*)va, file + phdr->offset + done, chunk);
			if(error != 0) return error;
		} else {
			int error = exec_read(ctx, (off_t)phdr->offset + done, (char*)va, chunk);
			if(error != 0) return error;
		}
		done += chunk;
	}
	return 0;
}

static int exec_elf_dynamic(struct exec_ctx* ctx, const struct elf32_ehdr* hdr, const struct elf32_phdr* phdrs, unsigned int interp) {
	unsigned char*	   ifile      = NULL;
	size_t		   ifile_size = 0;
	struct elf32_ehdr  ihdr;
	struct elf32_phdr* iphdrs = NULL;
	unsigned int	   main_span;
	unsigned int	   interp_span;
	unsigned int	   main_size;
	unsigned int	   interp_size;
	unsigned int	   phdr_end;
	unsigned int	   i;
	char		   path[ELF_MAX_INTERP];
	void*		   interp_base;
	struct vnode*	   interp_vnode = NULL;
	int		   zero_load;
	int		   error;

	if(hdr->type != ELF_ET_DYN) return -ENOEXEC;

	if(phdrs[interp].filesz == 0 || phdrs[interp].filesz > sizeof(path)) return -ENOEXEC;

	error = exec_read(ctx, (off_t)phdrs[interp].offset, path, phdrs[interp].filesz);
	if(error != 0) return error;

	if(path[phdrs[interp].filesz - 1] != '\0' || path[0] != '/') return -ENOEXEC;

	error = elf_span(phdrs, hdr->phnum, &main_span);
	if(error != 0) return error;
	if(hdr->entry >= main_span) return -ENOEXEC;

	zero_load = 0;
	for(i = 0; i < hdr->phnum; i++) {
		if(phdrs[i].type == ELF_PT_LOAD && phdrs[i].offset == 0 && phdrs[i].vaddr == 0) zero_load = 1;
	}
	if(!zero_load) return -ENOEXEC;

	error = elf_read_path(path, &ifile, &ifile_size, &interp_vnode);
	if(error != 0) return error;

	if(ifile_size < sizeof(ihdr)) {
		error = -ENOEXEC;
		goto out;
	}

	memcpy(&ihdr, ifile, sizeof(ihdr));

	if(ihdr.ident[0] != 0x7f || ihdr.ident[1] != 'E' || ihdr.ident[2] != 'L' || ihdr.ident[3] != 'F') {
		error = -ENOEXEC;
		goto out;
	}
	if(ihdr.ident[4] != 1 || ihdr.ident[5] != ELF_ENDIAN || ihdr.type != ELF_ET_DYN || ihdr.machine != _exec_elf_machine) {
		error = -ENOEXEC;
		goto out;
	}
	if(ihdr.phnum == 0 || ihdr.phnum > ELF_MAX_PHNUM || ihdr.phoff == 0 || ihdr.phentsize != sizeof(struct elf32_phdr)) {
		error = -ENOEXEC;
		goto out;
	}
	if(ihdr.phoff > ifile_size || (size_t)ihdr.phnum * sizeof(struct elf32_phdr) > ifile_size - ihdr.phoff) {
		error = -ENOEXEC;
		goto out;
	}

	iphdrs = vm_malloc_pressure((size_t)ihdr.phnum * sizeof(*iphdrs));
	if(iphdrs == NULL) {
		error = -ENOMEM;
		goto out;
	}
	memcpy(iphdrs, ifile + ihdr.phoff, (size_t)ihdr.phnum * sizeof(*iphdrs));

	error = elf_span(iphdrs, ihdr.phnum, &interp_span);
	if(error != 0) goto out;
	if(ihdr.entry == 0 || ihdr.entry >= interp_span) {
		error = -ENOEXEC;
		goto out;
	}

	zero_load = 0;
	for(i = 0; i < ihdr.phnum; i++) {
		if(iphdrs[i].type != ELF_PT_LOAD) continue;
		if(iphdrs[i].offset > ifile_size || iphdrs[i].filesz > ifile_size - iphdrs[i].offset) {
			error = -ENOEXEC;
			goto out;
		}
		if(iphdrs[i].offset == 0 && iphdrs[i].vaddr == 0) zero_load = 1;
	}
	if(!zero_load) {
		error = -ENOEXEC;
		goto out;
	}

	main_size   = (main_span + 15) & ~15U;
	interp_size = (interp_span + 15) & ~15U;

	if(main_size < main_span || interp_size < interp_span || main_size + interp_size < main_size) {
		error = -ENOEXEC;
		goto out;
	}

	error = exec_region(ctx, main_size + interp_size);
	if(error != 0) goto out;

	interp_base = (char*)ctx->base + main_size;

	if(ctx->paged) {
		for(i = 0; i < hdr->phnum && ctx->nfile_segs < 8; i++) {
			if(phdrs[i].type != ELF_PT_LOAD || phdrs[i].filesz == 0) continue;
			if((phdrs[i].flags & 5) != 5 || (phdrs[i].flags & 2)) continue;
			ctx->file_segs[ctx->nfile_segs].vnode  = ctx->vnode;
			ctx->file_segs[ctx->nfile_segs].va     = (unsigned int)ctx->base + phdrs[i].vaddr;
			ctx->file_segs[ctx->nfile_segs].off    = (long)phdrs[i].offset;
			ctx->file_segs[ctx->nfile_segs].filesz = phdrs[i].filesz;
			vnode_get(ctx->vnode);
			ctx->nfile_segs++;
		}
		for(i = 0; i < ihdr.phnum && ctx->nfile_segs < 8; i++) {
			if(iphdrs[i].type != ELF_PT_LOAD || iphdrs[i].filesz == 0) continue;
			if((iphdrs[i].flags & 5) != 5 || (iphdrs[i].flags & 2)) continue;
			ctx->file_segs[ctx->nfile_segs].vnode  = interp_vnode;
			ctx->file_segs[ctx->nfile_segs].va     = (unsigned int)interp_base + iphdrs[i].vaddr;
			ctx->file_segs[ctx->nfile_segs].off    = (long)iphdrs[i].offset;
			ctx->file_segs[ctx->nfile_segs].filesz = iphdrs[i].filesz;
			vnode_get(interp_vnode);
			ctx->nfile_segs++;
		}
	}

	for(i = 0; i < hdr->phnum; i++) {
		if(phdrs[i].type != ELF_PT_LOAD || phdrs[i].filesz == 0) continue;

		error = exec_load_seg(ctx, &phdrs[i], (char*)ctx->base, NULL);
		if(error != 0) goto out;
	}

	for(i = 0; i < ihdr.phnum; i++) {
		if(iphdrs[i].type != ELF_PT_LOAD || iphdrs[i].filesz == 0) continue;

		error = exec_load_seg(ctx, &iphdrs[i], (char*)interp_base, ifile);
		if(error != 0) goto out;
	}

	if(interp_vnode != NULL) {
		vnode_put(interp_vnode);
		interp_vnode = NULL;
	}

	phdr_end  = hdr->phoff + (unsigned int)hdr->phnum * sizeof(struct elf32_phdr);
	ctx->phdr = NULL;

	for(i = 0; i < hdr->phnum; i++) {
		if(phdrs[i].type != ELF_PT_LOAD) continue;
		if(hdr->phoff >= phdrs[i].offset && phdr_end <= phdrs[i].offset + phdrs[i].filesz) {
			ctx->phdr = (char*)ctx->base + phdrs[i].vaddr + (hdr->phoff - phdrs[i].offset);
			break;
		}
	}
	if(ctx->phdr == NULL) {
		error = -ENOEXEC;
		goto out;
	}

	ctx->entry	 = (char*)interp_base + ihdr.entry;
	ctx->interp_base = interp_base;
	ctx->main_entry	 = (char*)ctx->base + hdr->entry;
	ctx->phnum	 = hdr->phnum;
	ctx->phentsize	 = hdr->phentsize;
	ctx->dynamic	 = 1;

	error = 0;

out:
	if(interp_vnode != NULL) vnode_put(interp_vnode);
	free(iphdrs);
	free(ifile);
	return error;
}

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
	int		   interp;
	int		   error;

	phdrs	= NULL;
	shdrs	= NULL;
	syms	= NULL;
	symaddr = NULL;
	interp	= -1;

	error = exec_read(ctx, 0, &hdr, sizeof(hdr));
	if(error == -EIO) return -ENOEXEC;
	if(error != 0) return error;
	if(hdr.ident[0] != 0x7f || hdr.ident[1] != 'E' || hdr.ident[2] != 'L' || hdr.ident[3] != 'F') {
		return -ENOEXEC;
	}
	if(hdr.ident[4] != 1 || hdr.ident[5] != ELF_ENDIAN) {
		return -ENOEXEC;
	}
	if(hdr.type != ELF_ET_EXEC && hdr.type != ELF_ET_DYN) {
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

	phdrs = vm_malloc_pressure(sizeof(*phdrs) * hdr.phnum);
	if(phdrs == NULL) return -ENOMEM;

	error = exec_read(ctx, (off_t)hdr.phoff, phdrs, sizeof(*phdrs) * hdr.phnum);
	if(error != 0) goto out;

	for(i = 0; i < hdr.phnum; i++) {
		if(phdrs[i].type == ELF_PT_INTERP) interp = (int)i;
	}

#if MACHINE_HAS_SHARED_LIBS
	if(interp >= 0) {
		if(hdr.type != ELF_ET_DYN) {
			error = -ENOEXEC;
			goto out;
		}

		error = exec_elf_dynamic(ctx, &hdr, phdrs, (unsigned int)interp);
		goto out;
	}

	if(hdr.type == ELF_ET_DYN) {
		error = -ENOEXEC;
		goto out;
	}
#else
	if(interp >= 0 || hdr.type == ELF_ET_DYN) {
		error = -ENOEXEC;
		goto out;
	}
#endif

	error = elf_span(phdrs, hdr.phnum, &span);
	if(error != 0) goto out;

	if(hdr.entry >= span) {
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

	shdrs = vm_malloc_pressure(sizeof(*shdrs) * hdr.shnum);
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

	syms = vm_malloc_pressure(sizeof(*syms) * nsyms);
	if(syms == NULL) {
		error = -ENOMEM;
		goto out;
	}

	error = exec_read(ctx, (off_t)shdrs[symtab].offset, syms, sizeof(*syms) * nsyms);
	if(error != 0) goto out;

	symaddr = vm_malloc_pressure(sizeof(*symaddr) * nsyms);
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
		table = vm_malloc_pressure(shdrs[i].size);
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

				error = exec_elf_reloc_at(ctx, info & 0xff, P, bias, symaddr[sym], addend, rela);
				if(error != 0) break;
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

#endif
