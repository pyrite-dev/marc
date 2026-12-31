#include <dlfcn.h>
#include <sys/elf.h>
#include <sys/syscall.h>
#include <sys/mman.h>

#include <stddef.h>

#include "ldso.h"
#include "ldso_arch.h"

#define LDSO_MAX_MAPS	16
#define LDSO_MAX_NEEDED 16
#define LDSO_MAX_NAME	256
#define LDSO_TCB_SIZE	128

#define LDSO_PT_TLS 7

#define LDSO_TLS_TPOFF	  14
#define LDSO_TLS_DTPMOD32 35
#define LDSO_TLS_DTPOFF32 36
#define LDSO_TLS_TPOFF32  37

struct link_map {
	struct link_map* next;

	void*	     base;
	unsigned int span;
	char	     name[LDSO_MAX_NAME];
	int	     is_main;
	int	     mapped;

	char*	     tls_image;
	unsigned int tls_filesz;
	unsigned int tls_memsz;
	unsigned int tls_align;
	unsigned int tls_offset;

	struct elf32_dyn* dyn;
	struct elf32_sym* syms;
	const char*	  strtab;
	unsigned int	  strsz;
	const char*	  rpath;
	const char*	  runpath;
	unsigned int	  nsyms;
	unsigned int*	  hash;
	unsigned int	  nbucket;

	unsigned int	 refs;
	unsigned int	 nneeded;
	struct link_map* needed[LDSO_MAX_NEEDED];

	void*	      init;
	void*	      fini;
	unsigned int* init_array;
	unsigned int  init_arraysz;
	unsigned int* fini_array;
	unsigned int  fini_arraysz;
	int	      initialized;
	int	      initializing;

	struct elf32_rel*  rel;
	unsigned int	   relsz;
	struct elf32_rela* rela;
	unsigned int	   relasz;

	void*	     jmprel;
	unsigned int jmprelsz;
	int	     jmprel_rela;
};

static struct link_map	ldso_maps[LDSO_MAX_MAPS];
static struct link_map* ldso_head;
static unsigned int	ldso_nmaps;
static unsigned int	ldso_tls_size;
static unsigned int	ldso_tls_align;
static struct link_map* ldso_tls_maps[LDSO_MAX_MAPS];
static unsigned int	ldso_tls_nmaps;
static char		ldso_error[LDSO_MAX_NAME];
static int		ldso_error_set;
static const char*	ldso_diag_stage;
static int		ldso_diag_errno;

static void*		ldso_dlopen(const char* file, int mode);
static void*		ldso_dlsym(void* handle, const char* name);
static int		ldso_dlclose(void* handle);
static int		ldso_apply_rel(struct link_map* map, int rela);
static int		ldso_apply_jmprel(struct link_map* map);
static int		ldso_name_ok(struct link_map* map, unsigned int off);
static struct link_map* ldso_try_dir(const char* dir, const char* name, unsigned int name_len);
static char*		ldso_dlerror(void);

static struct link_map* ldso_load(const char* path);
static int		ldso_load_needed(struct link_map* map);
static void		ldso_unload_map(struct link_map* map);
static void		ldso_init_map(struct link_map* map);
static void		ldso_init_tree(struct link_map* map);
static void		ldso_fini_map(struct link_map* map);

static void ldso_memset(void* dst, int c, unsigned int len) {
	unsigned char* d = dst;

	while(len-- != 0) *d++ = (unsigned char)c;
}

static void ldso_memcpy(void* dst, const void* src, unsigned int len) {
	unsigned char*	     d = dst;
	const unsigned char* s = src;

	while(len-- != 0) *d++ = *s++;
}

static unsigned int ldso_strlen(const char* s) {
	unsigned int len = 0;

	while(s[len] != '\0') len++;

	return len;
}

static int ldso_strcmp(const char* a, const char* b) {
	unsigned int i = 0;

	while(a[i] != '\0' && a[i] == b[i]) i++;

	return (unsigned char)a[i] - (unsigned char)b[i];
}

static void ldso_strlcpy(char* dst, const char* src, unsigned int size) {
	unsigned int i;

	if(size == 0) return;

	for(i = 0; i + 1 < size && src[i] != '\0'; i++) dst[i] = src[i];

	dst[i] = '\0';
}

static void ldso_strlcat(char* dst, const char* src, unsigned int size) {
	unsigned int len = ldso_strlen(dst);
	unsigned int i	 = 0;

	if(len >= size) return;

	while(len + 1 < size && src[i] != '\0') dst[len++] = src[i++];

	dst[len] = '\0';
}

static void ldso_tls_parse(struct link_map* map, struct elf32_phdr* phdrs, unsigned int phnum, void* base) {
	unsigned int i;

	for(i = 0; i < phnum; i++) {
		if(phdrs[i].type != LDSO_PT_TLS) continue;

		map->tls_image	= (char*)base + phdrs[i].vaddr;
		map->tls_filesz = phdrs[i].filesz;
		map->tls_memsz	= phdrs[i].memsz;
		map->tls_align	= phdrs[i].align ? phdrs[i].align : 1;
		return;
	}
}

static void ldso_tls_assign(struct link_map* map) {
	unsigned int align;
	unsigned int bottom;

	if(map->tls_memsz == 0) {
		map->tls_offset = 0;
		return;
	}

	align = map->tls_align ? map->tls_align : 1;
	if(align > ldso_tls_align) ldso_tls_align = align;

	bottom		= (ldso_tls_size + map->tls_memsz + align - 1) & ~(align - 1);
	map->tls_offset = bottom;
	ldso_tls_size	= bottom;

	if(ldso_tls_nmaps < LDSO_MAX_MAPS) ldso_tls_maps[ldso_tls_nmaps++] = map;
}

void ldso_put32(void* ptr, unsigned int value) {
	unsigned char* p = ptr;

#if ELF_ENDIAN == 1
	p[0] = (unsigned char)value;
	p[1] = (unsigned char)(value >> 8);
	p[2] = (unsigned char)(value >> 16);
	p[3] = (unsigned char)(value >> 24);
#else
	p[0] = (unsigned char)(value >> 24);
	p[1] = (unsigned char)(value >> 16);
	p[2] = (unsigned char)(value >> 8);
	p[3] = (unsigned char)value;
#endif
}

unsigned int ldso_get32(const void* ptr) {
	const unsigned char* p = ptr;

#if ELF_ENDIAN == 1
	return (unsigned int)p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
#else
	return ((unsigned int)p[0] << 24) | ((unsigned int)p[1] << 16) | ((unsigned int)p[2] << 8) | (unsigned int)p[3];
#endif
}

static void ldso_write(const char* s);

static void ldso_diag(const char* stage, int err) {
	if(ldso_diag_stage != 0 && ldso_diag_errno != 2) return;
	ldso_diag_stage = stage;
	ldso_diag_errno = err;
}

static void ldso_write_num(int value) {
	char buf[16];
	int  i = 0;

	if(value == 0) {
		ldso_write("0");
		return;
	}
	if(value < 0) {
		ldso_write("-");
		value = -value;
	}
	while(value > 0 && i < (int)sizeof(buf) - 1) {
		buf[i++] = (char)('0' + value % 10);
		value /= 10;
	}
	while(i > 0) {
		char c[2];

		c[0] = buf[--i];
		c[1] = '\0';
		ldso_write(c);
	}
}

static int ldso_open(const char* path) {
	return (int)_syscall(SYS_open, (reg_t)path, 0, 0, 0, 0);
}

static int ldso_close(int fd) {
	return (int)_syscall(SYS_close, fd, 0, 0, 0, 0);
}

static int ldso_seek(int fd, unsigned int offset) {
	return (int)_syscall(SYS_seek, fd, (reg_t)offset, 0, 0, 0);
}

static int ldso_read_full(int fd, void* buffer, unsigned int len) {
	unsigned int done = 0;

	while(done < len) {
		int r = (int)_syscall(SYS_read, fd, (reg_t)((char*)buffer + done), len - done, 0, 0);

		if(r <= 0) {
			ldso_diag("read", r < 0 ? -r : 5);
			return -1;
		}

		done += (unsigned int)r;
	}

	return 0;
}

static void* ldso_halloc(unsigned int size) {
	int r = (int)_syscall(SYS_halloc, (reg_t)size, 0, 0, 0, 0);

	if(r <= 0) ldso_diag("halloc", r < 0 ? -r : 12);
	return r > 0 ? (void*)r : 0;
}

static int ldso_hfree(void* ptr) {
	return (int)_syscall(SYS_hfree, (reg_t)ptr, 0, 0, 0, 0);
}

static int ldso_munmap(void* ptr) {
	return (int)_syscall(SYS_munmap, (reg_t)ptr, 0, 0, 0, 0);
}

static void* ldso_mmap(int fd, unsigned int span, struct elf32_phdr* phdrs, unsigned int phnum) {
	struct mmap_seg segs[MMAP_MAX_SEGS];
	unsigned int	n = 0;
	unsigned int	i;
	int		r;

	for(i = 0; i < phnum; i++) {
		if(phdrs[i].type != ELF_PT_LOAD) continue;
		if(n >= MMAP_MAX_SEGS) return 0;
		segs[n].vaddr  = phdrs[i].vaddr;
		segs[n].offset = phdrs[i].offset;
		segs[n].filesz = phdrs[i].filesz;
		segs[n].memsz  = phdrs[i].memsz;
		segs[n].prot   = 0;
		if(phdrs[i].flags & 4) segs[n].prot |= PROT_READ;
		if(phdrs[i].flags & 2) segs[n].prot |= PROT_WRITE;
		if(phdrs[i].flags & 1) segs[n].prot |= PROT_EXEC;
		n++;
	}
	if(n == 0) return 0;

	r = (int)_syscall(SYS_mmap, fd, (reg_t)span, (reg_t)segs, (reg_t)n, 0);
	if(r <= 0) ldso_diag("mmap", r < 0 ? -r : 12);
	return r > 0 ? (void*)r : 0;
}

static void ldso_write(const char* s) {
	_syscall(SYS_write, 1, (reg_t)s, (reg_t)ldso_strlen(s), 0, 0);
}

static void ldso_set_error(const char* s) {
	ldso_strlcpy(ldso_error, s, sizeof(ldso_error));
	ldso_error_set = 1;
}

static void* ldso_fail(const char* s) {
	ldso_write("ld.so: ");
	ldso_write(s);
	ldso_write("\n");

	return 0;
}

static unsigned int ldso_auxv(unsigned int* auxv, unsigned int tag) {
	while(auxv[0] != ELF_AT_NULL) {
		if(auxv[0] == tag) return auxv[1];
		auxv += 2;
	}

	return 0;
}

static int ldso_phdr_span(struct elf32_phdr* phdrs, unsigned int phnum, unsigned int* span) {
	unsigned int i;
	unsigned int end;
	unsigned int max   = 0;
	unsigned int loads = 0;

	for(i = 0; i < phnum; i++) {
		if(phdrs[i].type != ELF_PT_LOAD) continue;
		if(phdrs[i].filesz > phdrs[i].memsz) return -1;

		end = phdrs[i].vaddr + phdrs[i].memsz;
		if(end < phdrs[i].vaddr) return -1;

		if(end > max) max = end;
		loads++;
	}

	if(loads == 0 || max == 0) return -1;

	*span = max;

	return 0;
}

static int ldso_parse_dynamic(struct link_map* map, struct elf32_dyn* dyn, unsigned int nsyms_hint) {
	unsigned int i;
	unsigned int hash_off	    = 0;
	unsigned int symtab_off	    = 0;
	unsigned int strtab_off	    = 0;
	unsigned int init_array_off = 0;
	unsigned int fini_array_off = 0;
	unsigned int rpath_off	    = 0;
	unsigned int runpath_off    = 0;
	unsigned int nsyms	    = 0;

	map->dyn = dyn;

	for(i = 0; dyn[i].tag != DT_NULL; i++) {
		switch(dyn[i].tag) {
		case DT_HASH:
			map->hash = (unsigned int*)((char*)map->base + dyn[i].un.ptr);
			hash_off  = dyn[i].un.ptr;
			break;
		case DT_SYMTAB:
			map->syms  = (struct elf32_sym*)((char*)map->base + dyn[i].un.ptr);
			symtab_off = dyn[i].un.ptr;
			break;
		case DT_STRTAB:
			map->strtab = (const char*)((char*)map->base + dyn[i].un.ptr);
			strtab_off  = dyn[i].un.ptr;
			break;
		case DT_RPATH:
			rpath_off = dyn[i].un.val;
			break;
		case DT_RUNPATH:
			runpath_off = dyn[i].un.val;
			break;
		case DT_STRSZ:
			map->strsz = dyn[i].un.val;
			break;
		case DT_SYMENT:
			if(dyn[i].un.val != sizeof(struct elf32_sym)) return -1;
			break;
		case DT_REL:
			map->rel = (struct elf32_rel*)((char*)map->base + dyn[i].un.ptr);
			break;
		case DT_RELSZ:
			map->relsz = dyn[i].un.val;
			break;
		case DT_RELA:
			map->rela = (struct elf32_rela*)((char*)map->base + dyn[i].un.ptr);
			break;
		case DT_RELASZ:
			map->relasz = dyn[i].un.val;
			break;
		case DT_JMPREL:
			map->jmprel = (void*)((char*)map->base + dyn[i].un.ptr);
			break;
		case DT_PLTRELSZ:
			map->jmprelsz = dyn[i].un.val;
			break;
		case DT_PLTREL:
			map->jmprel_rela = dyn[i].un.val == DT_RELA;
			break;
		case DT_INIT:
			if(dyn[i].un.ptr != 0) map->init = (void*)((char*)map->base + dyn[i].un.ptr);
			break;
		case DT_FINI:
			if(dyn[i].un.ptr != 0) map->fini = (void*)((char*)map->base + dyn[i].un.ptr);
			break;
		case DT_INIT_ARRAY:
			init_array_off = dyn[i].un.ptr;
			if(dyn[i].un.ptr != 0) map->init_array = (unsigned int*)((char*)map->base + dyn[i].un.ptr);
			break;
		case DT_INIT_ARRAYSZ:
			map->init_arraysz = dyn[i].un.val;
			break;
		case DT_FINI_ARRAY:
			fini_array_off = dyn[i].un.ptr;
			if(dyn[i].un.ptr != 0) map->fini_array = (unsigned int*)((char*)map->base + dyn[i].un.ptr);
			break;
		case DT_FINI_ARRAYSZ:
			map->fini_arraysz = dyn[i].un.val;
			break;
		}
	}

	if(map->syms == 0 || map->strtab == 0 || map->strsz == 0) return -1;

	if(map->hash != 0) {
		unsigned int hash_words;

		if(hash_off > map->span || map->span - hash_off < 2 * sizeof(unsigned int)) return -1;
		map->nbucket = ldso_get32((char*)map->hash);
		nsyms	     = ldso_get32((char*)map->hash + sizeof(unsigned int));
		hash_words   = (map->span - hash_off - 2 * sizeof(unsigned int)) / sizeof(unsigned int);
		if(map->nbucket == 0 || nsyms == 0) return -1;
		if(map->nbucket > hash_words || nsyms > hash_words - map->nbucket) return -1;
	} else if(nsyms_hint != 0) {
		nsyms = nsyms_hint;
	} else {
		return -1;
	}

	if(nsyms == 0) return -1;
	if(symtab_off > map->span || nsyms > (map->span - symtab_off) / sizeof(struct elf32_sym)) return -1;
	if(strtab_off > map->span || map->strsz > map->span - strtab_off) return -1;

	if(rpath_off != 0) {
		if(!ldso_name_ok(map, rpath_off)) return -1;
		map->rpath = map->strtab + rpath_off;
	}
	if(runpath_off != 0) {
		if(!ldso_name_ok(map, runpath_off)) return -1;
		map->runpath = map->strtab + runpath_off;
	}

	if(map->init_arraysz != 0) {
		if(init_array_off > map->span || map->init_arraysz > map->span - init_array_off) return -1;
	}
	if(map->fini_arraysz != 0) {
		if(fini_array_off > map->span || map->fini_arraysz > map->span - fini_array_off) return -1;
	}

	map->nsyms = nsyms;

	return 0;
}

static int ldso_name_ok(struct link_map* map, unsigned int off) {
	unsigned int i;

	if(off >= map->strsz) return 0;

	for(i = off; i < map->strsz; i++) {
		if(map->strtab[i] == '\0') return 1;
	}

	return 0;
}

static unsigned int ldso_elf_hash(const char* name) {
	unsigned int h = 0;
	unsigned int g;

	while(*name != '\0') {
		h = (h << 4) + (unsigned char)*name++;

		g = h & 0xf0000000U;
		if(g != 0) h ^= g >> 24;
		h &= ~g;
	}

	return h;
}

static int ldso_find_in(struct link_map* map, const char* name, unsigned int* addr) {
	unsigned int i;

	if(map->hash != 0 && map->nbucket != 0) {
		unsigned int* buckets = map->hash + 2;
		unsigned int* chains  = buckets + map->nbucket;
		unsigned int  idx     = ldso_get32((char*)buckets + (ldso_elf_hash(name) % map->nbucket) * sizeof(unsigned int));
		unsigned int  left    = map->nsyms;

		while(idx != 0 && idx < map->nsyms && left-- != 0) {
			struct elf32_sym* sym = &map->syms[idx];

			if(sym->shndx != ELF_SHN_UNDEF && ELF32_ST_BIND(sym->info) != STB_LOCAL &&
			   ldso_name_ok(map, sym->name) && ldso_strcmp(map->strtab + sym->name, name) == 0) {
				if(sym->shndx == ELF_SHN_ABS)
					*addr = sym->value;
				else
					*addr = (unsigned int)map->base + sym->value;

				return 0;
			}

			idx = ldso_get32((char*)chains + idx * sizeof(unsigned int));
		}

		return -1;
	}

	for(i = 0; i < map->nsyms; i++) {
		struct elf32_sym* sym = &map->syms[i];

		if(sym->shndx == ELF_SHN_UNDEF) continue;
		if(ELF32_ST_BIND(sym->info) == STB_LOCAL) continue;
		if(!ldso_name_ok(map, sym->name)) continue;
		if(ldso_strcmp(map->strtab + sym->name, name) != 0) continue;

		if(sym->shndx == ELF_SHN_ABS)
			*addr = sym->value;
		else
			*addr = (unsigned int)map->base + sym->value;

		return 0;
	}

	return -1;
}

static void* ldso_lookup_in(struct link_map* map, const char* name) {
	unsigned int addr;

	if(ldso_find_in(map, name, &addr) == 0) return (void*)addr;

	return 0;
}

static int ldso_find_global(const char* name, unsigned int* addr) {
	struct link_map* map;

	for(map = ldso_head; map != NULL; map = map->next) {
		if(ldso_find_in(map, name, addr) == 0) return 0;
	}

	return -1;
}

static int ldso_find_global_tls(const char* name, struct link_map** out_map, unsigned int* out_val) {
	struct link_map* map;
	unsigned int	 i;

	for(map = ldso_head; map != NULL; map = map->next) {
		for(i = 0; i < map->nsyms; i++) {
			struct elf32_sym* sym = &map->syms[i];

			if(sym->shndx == ELF_SHN_UNDEF) continue;
			if(ELF32_ST_BIND(sym->info) == STB_LOCAL) continue;
			if(!ldso_name_ok(map, sym->name)) continue;
			if(ldso_strcmp(map->strtab + sym->name, name) != 0) continue;

			*out_map = map;
			*out_val = sym->value;
			return 0;
		}
	}

	return -1;
}

static int ldso_find_global_except(struct link_map* except, const char* name, unsigned int* addr) {
	struct link_map* map;

	for(map = ldso_head; map != NULL; map = map->next) {
		if(map == except) continue;
		if(ldso_find_in(map, name, addr) == 0) return 0;
	}

	return -1;
}

static int ldso_setup_tls(void) {
	unsigned int   i;
	unsigned int   align;
	unsigned int   total;
	unsigned char* tmpl;
	unsigned char* raw;
	unsigned int   tp;
	unsigned int   addr;

	align = ldso_tls_align;
	if(align < 16) align = 16;

	tmpl = 0;
	if(ldso_tls_size != 0) {
		tmpl = ldso_halloc(ldso_tls_size);
		if(tmpl == 0) return -1;
		ldso_memset(tmpl, 0, ldso_tls_size);

		for(i = 0; i < ldso_tls_nmaps; i++) {
			struct link_map* map = ldso_tls_maps[i];
			unsigned int	 start;
			unsigned int	 filesz;

			if(map == 0 || map->tls_memsz == 0) continue;

			start  = ldso_tls_size - map->tls_offset;
			filesz = map->tls_filesz;
			if(filesz > map->tls_memsz) filesz = map->tls_memsz;

			if(filesz != 0) ldso_memcpy(tmpl + start, map->tls_image, filesz);
		}
	}

	total = ldso_tls_size + align * 2 + LDSO_TCB_SIZE;
	raw   = ldso_halloc(total);
	if(raw == 0) return -1;
	ldso_memset(raw, 0, total);

	tp = ((unsigned int)raw + ldso_tls_size + align - 1) & ~(align - 1);
	if(ldso_tls_size != 0 && tmpl != 0)
		ldso_memcpy((void*)(tp - ldso_tls_size), tmpl, ldso_tls_size);
	ldso_memset((void*)tp, 0, LDSO_TCB_SIZE);
	ldso_put32((void*)tp, tp);

	if(ldso_find_global("__tls_template", &addr) == 0) *(void**)addr = tmpl;
	if(ldso_find_global("__tls_size", &addr) == 0) *(unsigned int*)addr = ldso_tls_size;
	if(ldso_find_global("__tls_align", &addr) == 0) *(unsigned int*)addr = align;

	_syscall(SYS_set_thread_area, (reg_t)tp, 0, 0, 0, 0);

	return 0;
}

static int ldso_apply_one(struct link_map* map, unsigned int offset, unsigned int info, int addend, int rela) {
	unsigned int	  type	 = ELF32_R_TYPE(info);
	unsigned int	  symidx = ELF32_R_SYM(info);
	unsigned int	  S	 = 0;
	unsigned int	  P;
	unsigned int*	  where;
	struct elf32_sym* sym = 0;

	if(offset > map->span) return -1;

	P     = (unsigned int)map->base + offset;
	where = (unsigned int*)P;

	if(symidx != 0) {
		if(symidx >= map->nsyms) return -1;

		sym = &map->syms[symidx];

		if(ELF32_ST_BIND(sym->info) == STB_LOCAL) {
			if(sym->shndx == ELF_SHN_ABS)
				S = sym->value;
			else if(sym->shndx != ELF_SHN_UNDEF)
				S = (unsigned int)map->base + sym->value;
		} else {
			if(!ldso_name_ok(map, sym->name)) return -1;

			if(ldso_find_global(map->strtab + sym->name, &S) != 0) {
				if(sym->shndx == ELF_SHN_ABS)
					S = sym->value;
				else if(sym->shndx != ELF_SHN_UNDEF)
					S = (unsigned int)map->base + sym->value;
				else if(ELF32_ST_BIND(sym->info) == STB_WEAK)
					S = 0;
				else {
					ldso_write("ld.so: unresolved ");
					ldso_write(map->strtab + sym->name);
					ldso_write("\n");
					return -1;
				}
			}
		}
	}

	if(type == LDSO_TLS_TPOFF || type == LDSO_TLS_DTPMOD32 ||
	   type == LDSO_TLS_DTPOFF32 || type == LDSO_TLS_TPOFF32) {
		struct link_map* defmap = 0;
		unsigned int	 symval = 0;
		unsigned int	 value;

		if(sym == 0) return -1;

		if(ELF32_ST_BIND(sym->info) == STB_LOCAL || sym->shndx != ELF_SHN_UNDEF) {
			defmap = map;
			symval = sym->value;
		} else {
			if(!ldso_name_ok(map, sym->name)) return -1;
			if(ldso_find_global_tls(map->strtab + sym->name, &defmap, &symval) != 0) return -1;
		}

		if(map->span - offset < 4) return -1;

		if(type == LDSO_TLS_DTPOFF32)
			value = symval;
		else if(type == LDSO_TLS_DTPMOD32)
			value = defmap->tls_offset;
		else
			value = symval - defmap->tls_offset;

		if(rela) value += (unsigned int)addend;
		else
			value += ldso_get32(where);

		ldso_put32(where, value);
		return 0;
	}

	if(type == LDSO_R_COPY) {
		if(sym == 0 || sym->size == 0) return -1;
		if(!ldso_name_ok(map, sym->name)) return -1;
		if(ldso_find_global_except(map, map->strtab + sym->name, &S) != 0) return -1;
		if(map->span - offset < sym->size) return -1;

		ldso_memcpy((char*)where, (char*)S, sym->size);

		return 0;
	}

	if(map->span - offset < 4) return -1;

	return ldso_apply_reloc(type, where, (unsigned int)map->base, P, S, addend, rela);
}

static int ldso_apply_rel(struct link_map* map, int rela) {
	unsigned char* table;
	unsigned int   size;
	unsigned int   entsize;
	unsigned int   i;

	if(rela) {
		table	= (unsigned char*)map->rela;
		size	= map->relasz;
		entsize = sizeof(struct elf32_rela);
	} else {
		table	= (unsigned char*)map->rel;
		size	= map->relsz;
		entsize = sizeof(struct elf32_rel);
	}

	for(i = 0; i + entsize <= size; i += entsize) {
		unsigned int offset;
		unsigned int info;
		int	     addend = 0;

		if(rela) {
			struct elf32_rela* r = (struct elf32_rela*)(table + i);

			offset = r->offset;
			info   = r->info;
			addend = r->addend;
		} else {
			struct elf32_rel* r = (struct elf32_rel*)(table + i);

			offset = r->offset;
			info   = r->info;
		}

		if(ldso_apply_one(map, offset, info, addend, rela) != 0) return -1;
	}

	return 0;
}

static int ldso_apply_jmprel(struct link_map* map) {
	unsigned char* table;
	unsigned int   size;
	unsigned int   entsize;
	unsigned int   i;

	if(map->jmprel == 0 || map->jmprelsz == 0) return 0;

	table	= (unsigned char*)map->jmprel;
	size	= map->jmprelsz;
	entsize = map->jmprel_rela ? sizeof(struct elf32_rela) : sizeof(struct elf32_rel);

	for(i = 0; i + entsize <= size; i += entsize) {
		unsigned int offset;
		unsigned int info;
		int	     addend = 0;

		if(map->jmprel_rela) {
			struct elf32_rela* r = (struct elf32_rela*)(table + i);

			offset = r->offset;
			info   = r->info;
			addend = r->addend;
		} else {
			struct elf32_rel* r = (struct elf32_rel*)(table + i);

			offset = r->offset;
			info   = r->info;
		}

		if(ldso_apply_one(map, offset, info, addend, map->jmprel_rela) != 0) return -1;
	}

	return 0;
}

static int ldso_reloc_map(struct link_map* map) {
	if(map->rel != 0 && map->relsz != 0) {
		if(ldso_apply_rel(map, 0) != 0) return -1;
	}
	if(map->rela != 0 && map->relasz != 0) {
		if(ldso_apply_rel(map, 1) != 0) return -1;
	}
	if(ldso_apply_jmprel(map) != 0) return -1;

	return 0;
}

static struct link_map* ldso_find_path(const char* path) {
	struct link_map* map;

	for(map = ldso_head; map != NULL; map = map->next) {
		if(ldso_strcmp(map->name, path) == 0) return map;
	}

	return 0;
}

static void ldso_unlink(struct link_map* map) {
	struct link_map** link;

	for(link = &ldso_head; *link != NULL; link = &(*link)->next) {
		if(*link == map) {
			*link = map->next;
			return;
		}
	}
}

static void ldso_init_map(struct link_map* map) {
	unsigned int i;

	if(map->initialized) return;

	if(map->init != 0) ((void (*)(void))map->init)();

	for(i = 0; i + 4 <= map->init_arraysz; i += 4) {
		void (*fn)(void) = (void (*)(void))(unsigned long)ldso_get32((char*)map->init_array + i);

		if(fn != 0) fn();
	}

	map->initialized = 1;
}

static void ldso_init_tree(struct link_map* map) {
	unsigned int i;

	if(map->initialized || map->initializing) return;

	map->initializing = 1;

	for(i = 0; i < map->nneeded; i++) {
		struct link_map* dep = map->needed[i];

		if(dep != 0 && !dep->initialized) ldso_init_tree(dep);
	}

	ldso_init_map(map);
	map->initializing = 0;
}

static void ldso_fini_map(struct link_map* map) {
	unsigned int i;

	if(!map->initialized) return;

	for(i = map->fini_arraysz & ~3U; i > 0; i -= 4) {
		void (*fn)(void) = (void (*)(void))(unsigned long)ldso_get32((char*)map->fini_array + i - 4);

		if(fn != 0) fn();
	}

	if(map->fini != 0) ((void (*)(void))map->fini)();

	map->initialized = 0;
}

static void ldso_unload_map(struct link_map* map) {
	unsigned int i;

	if(map == 0 || map->is_main) return;

	if(map->initialized) ldso_fini_map(map);

	ldso_unlink(map);

	if(map->base != 0) {
		if(map->mapped) ldso_munmap(map->base);
		else
			ldso_hfree(map->base);
	}

	for(i = 0; i < map->nneeded; i++) {
		struct link_map* dep = map->needed[i];

		if(dep == 0) continue;

		if(dep->refs > 0) dep->refs--;

		if(dep->refs == 0 && !dep->is_main) ldso_unload_map(dep);
	}

	if(ldso_nmaps > 0) ldso_nmaps--;

	ldso_memset(map, 0, sizeof(*map));
}

static struct link_map* ldso_try_dir(const char* dir, const char* name, unsigned int name_len) {
	char		 path[LDSO_MAX_NAME];
	unsigned int	 dlen = ldso_strlen(dir);
	struct link_map* map;

	if(dlen + name_len + 1 > sizeof(path)) return 0;

	ldso_strlcpy(path, dir, sizeof(path));
	ldso_strlcat(path, name, sizeof(path));

	map = ldso_find_path(path);
	if(map != 0) return map;

	return ldso_load(path);
}

static struct link_map* ldso_load_dep(struct link_map* requester, const char* name) {
	char		 path[LDSO_MAX_NAME];
	struct link_map* map;
	unsigned int	 len  = ldso_strlen(name);
	const char*	 dirs = 0;

	if(name[0] == '/') {
		map = ldso_find_path(name);
		return map != 0 ? map : ldso_load(name);
	}

	if(len + 2 >= sizeof(path)) return 0;

	if(requester != 0) {
		if(requester->runpath != 0) dirs = requester->runpath;
		else if(requester->rpath != 0)
			dirs = requester->rpath;
	}

	while(dirs != 0 && *dirs != '\0') {
		const char*  start = dirs;
		unsigned int dlen  = 0;
		unsigned int d;

		while(start[dlen] != '\0' && start[dlen] != ':') dlen++;
		dirs = start[dlen] == ':' ? start + dlen + 1 : start + dlen;

		if(dlen == 0) continue;
		if(dlen + 1 + len + 1 > sizeof(path)) continue;

		for(d = 0; d < dlen; d++) path[d] = start[d];
		path[dlen] = '/';
		ldso_strlcpy(path + dlen + 1, name, sizeof(path) - dlen - 1);

		map = ldso_find_path(path);
		if(map != 0) return map;

		map = ldso_load(path);
		if(map != 0) return map;
		if(ldso_diag_errno != 0 && ldso_diag_errno != 2) return 0;
	}

	map = ldso_try_dir("/lib/", name, len);
	if(map != 0 || (ldso_diag_errno != 0 && ldso_diag_errno != 2)) return map;

	map = ldso_try_dir("/usr/lib/", name, len);
	if(map != 0 || (ldso_diag_errno != 0 && ldso_diag_errno != 2)) return map;

	map = ldso_try_dir("/usr/X11/lib/", name, len);
	if(map != 0 || (ldso_diag_errno != 0 && ldso_diag_errno != 2)) return map;

	return ldso_try_dir("/usr/pkg/lib/", name, len);
}

static int ldso_load_needed(struct link_map* map) {
	unsigned int i;
	unsigned int j;

	if(map->dyn == 0) return -1;

	for(i = 0; map->dyn[i].tag != DT_NULL; i++) {
		unsigned int	 off;
		const char*	 name;
		struct link_map* dep;

		if(map->dyn[i].tag != DT_NEEDED) continue;

		off = map->dyn[i].un.val;
		if(!ldso_name_ok(map, off)) return -1;

		name		= map->strtab + off;
		ldso_diag_stage = 0;
		ldso_diag_errno = 0;
		dep		= ldso_load_dep(map, name);
		if(dep == 0) {
			ldso_write("ld.so: cannot load ");
			ldso_write(name);
			if(ldso_diag_stage != 0) {
				ldso_write(": ");
				ldso_write(ldso_diag_stage);
				ldso_write(" errno ");
				ldso_write_num(ldso_diag_errno);
			}
			ldso_write("\n");
			return -1;
		}

		for(j = 0; j < map->nneeded; j++) {
			if(map->needed[j] == dep) break;
		}

		if(j == map->nneeded) {
			if(map->nneeded >= LDSO_MAX_NEEDED) return -1;

			map->needed[map->nneeded++] = dep;
			dep->refs++;
		}
	}

	return 0;
}

static void ldso_exit_fini(void) {
	struct link_map* list[LDSO_MAX_MAPS];
	struct link_map* map;
	unsigned int	 n = 0;

	for(map = ldso_head; map != 0 && n < LDSO_MAX_MAPS; map = map->next) list[n++] = map;

	while(n > 0) {
		map = list[--n];
		if(map->initialized) ldso_fini_map(map);
	}
}

static void ldso_register_fini(struct link_map* main_map) {
	unsigned int addr;
	void (*fn)(void (*)(void));

	(void)main_map;

	if(ldso_find_global("atexit", &addr) != 0) return;

	fn = (void (*)(void (*)(void)))addr;
	fn(ldso_exit_fini);
}

static struct link_map* ldso_load(const char* path) {
	struct elf32_ehdr  eh;
	struct elf32_phdr* phdrs;
	struct elf32_phdr  phdrbuf[LDSO_MAX_PHDR];
	struct elf32_shdr  shdr;
	struct elf32_dyn*  dyn	 = 0;
	struct link_map*   map	 = 0;
	void*		   image = 0;
	unsigned int	   span;
	unsigned int	   phbytes;
	unsigned int	   nsyms_hint = 0;
	unsigned int	   i;
	int		   fd;
	int		   linked = 0;
	int		   mapped = 0;
	int		   error  = -1;

	fd = ldso_open(path);
	if(fd < 0) {
		ldso_diag("open", -fd);
		return 0;
	}

	if(ldso_read_full(fd, &eh, sizeof(eh)) != 0) goto out;

	if(eh.ident[0] != 0x7f || eh.ident[1] != 'E' || eh.ident[2] != 'L' || eh.ident[3] != 'F' ||
	   eh.ident[4] != 1 || eh.ident[5] != ELF_ENDIAN || eh.type != ELF_ET_DYN ||
	   eh.machine != LDSO_MACHINE || eh.phnum == 0 || eh.phnum > LDSO_MAX_PHDR ||
	   eh.phoff == 0 || eh.phentsize != sizeof(struct elf32_phdr)) {
		ldso_diag("elf", 8);
		goto out;
	}

	if(eh.shoff != 0 && eh.shnum != 0 && eh.shnum <= 256 &&
	   eh.shentsize == sizeof(struct elf32_shdr)) {
		const char* saved_stage = ldso_diag_stage;
		int	    saved_errno = ldso_diag_errno;
		for(i = 0; i < eh.shnum; i++) {
			if(ldso_seek(fd, eh.shoff + i * sizeof(shdr)) < 0) break;
			if(ldso_read_full(fd, &shdr, sizeof(shdr)) != 0) break;
			if(shdr.type != ELF_SHT_DYNSYM) continue;
			if(shdr.entsize != sizeof(struct elf32_sym)) continue;
			if(shdr.size % shdr.entsize != 0) continue;

			nsyms_hint = shdr.size / shdr.entsize;
			break;
		}
		ldso_diag_stage = saved_stage;
		ldso_diag_errno = saved_errno;
	}

	phbytes = eh.phnum * sizeof(struct elf32_phdr);
	phdrs	= phdrbuf;

	{
		int r = ldso_seek(fd, eh.phoff);

		if(r < 0) {
			ldso_diag("seek", -r);
			goto out;
		}
	}
	if(ldso_read_full(fd, phdrs, phbytes) != 0) goto out;

	if(ldso_phdr_span(phdrs, eh.phnum, &span) != 0) {
		ldso_diag("span", 8);
		goto out;
	}

	ldso_diag_stage = 0;
	ldso_diag_errno = 0;
	image = ldso_mmap(fd, span, phdrs, eh.phnum);
	if(image != 0) mapped = 1;
	if(image == 0 && ldso_diag_errno == 12) goto out;
	if(image == 0) {
		image = ldso_halloc(span);
		if(image == 0) goto out;

		for(i = 0; i < eh.phnum; i++) {
			if(phdrs[i].type != ELF_PT_LOAD || phdrs[i].filesz == 0) continue;
			if(phdrs[i].vaddr + phdrs[i].filesz < phdrs[i].vaddr) {
				ldso_diag("elf", 8);
				goto out;
			}
			{
				int r = ldso_seek(fd, phdrs[i].offset);

				if(r < 0) {
					ldso_diag("seek", -r);
					goto out;
				}
			}
			if(ldso_read_full(fd, (char*)image + phdrs[i].vaddr, phdrs[i].filesz) != 0) goto out;
		}
	}

	for(i = 0; i < eh.phnum; i++) {
		if(phdrs[i].type == ELF_PT_DYNAMIC) {
			dyn = (struct elf32_dyn*)((char*)image + phdrs[i].vaddr);
			break;
		}
	}
	if(dyn == 0) {
		ldso_diag("dynamic", 8);
		goto out;
	}

	for(i = 0; i < LDSO_MAX_MAPS; i++) {
		if(ldso_maps[i].base == 0) break;
	}
	if(i == LDSO_MAX_MAPS) {
		ldso_diag("maps", 12);
		goto out;
	}

	map = &ldso_maps[i];
	ldso_memset(map, 0, sizeof(*map));

	map->base    = image;
	map->span    = span;
	map->is_main = 0;
	map->mapped  = mapped;
	ldso_strlcpy(map->name, path, sizeof(map->name));

	if(ldso_parse_dynamic(map, dyn, nsyms_hint) != 0) {
		ldso_diag("parse", 8);
		goto out;
	}
	ldso_tls_parse(map, phdrs, eh.phnum, image);
	ldso_tls_assign(map);

	{
		struct link_map* tail = ldso_head;

		while(tail->next != 0) tail = tail->next;
		tail->next = map;
	}

	ldso_nmaps++;
	linked = 1;

	if(ldso_load_needed(map) != 0) goto out;
	if(ldso_reloc_map(map) != 0) {
		ldso_diag("reloc", 8);
		ldso_write("ld.so: relocations failed for ");
		ldso_write(path);
		ldso_write("\n");
		goto out;
	}

	error = 0;

out:
	if(fd >= 0) ldso_close(fd);

	if(error != 0) {
		if(linked) {
			ldso_unload_map(map);
		} else if(image != 0) {
			if(mapped) ldso_munmap(image);
			else
				ldso_hfree(image);
			if(map != 0) ldso_memset(map, 0, sizeof(*map));
		}
	}

	return error == 0 ? map : 0;
}

static void ldso_install_ops(struct link_map* main_map) {
	unsigned int	 addr;
	struct ldso_ops* ops;

	(void)main_map;

	if(ldso_find_global("__ldso_ops", &addr) != 0) return;

	ops	     = (struct ldso_ops*)addr;
	ops->dlopen  = ldso_dlopen;
	ops->dlsym   = ldso_dlsym;
	ops->dlclose = ldso_dlclose;
	ops->dlerror = ldso_dlerror;
}

void* ldso_main(int argc, char** argv, char** envp, unsigned int* auxv) {
	struct link_map*   main_map;
	struct elf32_phdr* phdrs;
	struct elf32_dyn*  dyn = 0;
	struct elf32_ehdr* eh;
	unsigned int	   phnum;
	unsigned int	   phentsize;
	unsigned int	   span;
	unsigned int	   i;
	void*		   phdr;
	void*		   main_base = 0;
	void*		   entry;

	if(auxv == 0) return ldso_fail("no auxv");

	phdr	  = (void*)ldso_auxv(auxv, ELF_AT_PHDR);
	phnum	  = ldso_auxv(auxv, ELF_AT_PHNUM);
	phentsize = ldso_auxv(auxv, ELF_AT_PHENT);
	entry	  = (void*)ldso_auxv(auxv, ELF_AT_ENTRY);

	if(phdr == 0 || phnum == 0 || phentsize != sizeof(struct elf32_phdr) || entry == 0) return ldso_fail("bad auxv");

	phdrs = (struct elf32_phdr*)phdr;

	for(i = 0; i < phnum; i++) {
		if(phdrs[i].type == ELF_PT_PHDR) {
			main_base = (void*)((char*)phdr - phdrs[i].vaddr);
			break;
		}
	}
	if(main_base == 0) main_base = (void*)((char*)phdr - sizeof(struct elf32_ehdr));

	eh = (struct elf32_ehdr*)main_base;

	if(eh->ident[0] != 0x7f || eh->ident[1] != 'E' || eh->ident[2] != 'L' || eh->ident[3] != 'F') return ldso_fail("bad executable");
	if(eh->ident[4] != 1 || eh->ident[5] != ELF_ENDIAN) return ldso_fail("bad executable");
	if(eh->type != ELF_ET_DYN || eh->machine != LDSO_MACHINE) return ldso_fail("bad executable");

	for(i = 0; i < phnum; i++) {
		if(phdrs[i].type == ELF_PT_DYNAMIC) {
			dyn = (struct elf32_dyn*)((char*)main_base + phdrs[i].vaddr);
			break;
		}
	}
	if(dyn == 0) return ldso_fail("no dynamic section");

	if(ldso_phdr_span(phdrs, phnum, &span) != 0) return ldso_fail("bad executable");

	main_map = &ldso_maps[0];
	ldso_memset(main_map, 0, sizeof(*main_map));

	main_map->base	  = main_base;
	main_map->span	  = span;
	main_map->is_main = 1;
	ldso_strlcpy(main_map->name, "<main>", sizeof(main_map->name));

	if(ldso_parse_dynamic(main_map, dyn, 0) != 0) return ldso_fail("bad dynamic section");
	ldso_tls_parse(main_map, phdrs, phnum, main_base);
	ldso_tls_assign(main_map);

	main_map->refs = 1;
	ldso_head      = main_map;
	ldso_nmaps     = 1;

	if(ldso_load_needed(main_map) != 0) return ldso_fail("cannot load dependencies");
	if(ldso_reloc_map(main_map) != 0) return ldso_fail("relocation failed");

	{
		unsigned int addr;
		if(ldso_find_global("environ", &addr) == 0)
			*(char***)addr = envp;
		if(ldso_find_global("__progname", &addr) == 0)
			*(char**)addr = (argv != 0 && argv[0] != 0) ? argv[0] : "";
	}

	if(ldso_setup_tls() != 0) return ldso_fail("cannot set up TLS");

	ldso_init_tree(main_map);
	ldso_register_fini(main_map);
	ldso_install_ops(main_map);

	return entry;
}

static void* ldso_dlopen(const char* file, int mode) {
	struct link_map* map;

	(void)mode;

	if(file == 0) return ldso_head;

	map = ldso_find_path(file);
	if(map != 0) {
		map->refs++;
		return map;
	}

	map = ldso_load(file);
	if(map == 0) {
		ldso_set_error("cannot load shared library");
		return 0;
	}

	map->refs++;
	ldso_init_tree(map);

	return map;
}

static void* ldso_dlsym(void* handle, const char* name) {
	struct link_map* map;

	if(name == 0) return 0;

	if(handle == 0) {
		unsigned int addr;

		if(ldso_find_global(name, &addr) == 0) return (void*)addr;
		return 0;
	}

	for(map = ldso_head; map != NULL; map = map->next) {
		if(map == (struct link_map*)handle) break;
	}
	if(map == NULL) return 0;

	return ldso_lookup_in(map, name);
}

static int ldso_dlclose(void* handle) {
	struct link_map* map;

	if(handle == 0) return -1;

	for(map = ldso_head; map != NULL; map = map->next) {
		if(map == (struct link_map*)handle) break;
	}

	if(map == NULL) return -1;
	if(map->is_main) return 0;
	if(map->refs == 0) return 0;

	map->refs--;

	if(map->refs == 0) ldso_unload_map(map);

	return 0;
}

static char* ldso_dlerror(void) {
	if(!ldso_error_set) return 0;

	ldso_error_set = 0;

	return ldso_error;
}
