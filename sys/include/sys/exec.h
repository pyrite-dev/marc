#ifndef __SYS_EXEC_H__
#define __SYS_EXEC_H__

#include <sys/cdefs.h>
#include <sys/types.h>
#include <sys/vfs.h>
#include <sys/vm.h>

#include <stddef.h>

struct exec_ctx {
	struct vnode* vnode;
	void*	      raw;
	unsigned int* raw_pages;
	int	      raw_npages;
	size_t	      raw_size;
	void*	      base; /* 16-aligned load base inside raw */
	size_t	      span; /* bytes the sections occupy from base */
	void*	      entry;
	void*	      main_entry;
	void*	      interp_base;
	void*	      phdr;
	unsigned int  phnum;
	unsigned int  phentsize;
	int	      dynamic;
	int	      slot; /* raw is a reserved swap slot home */
	int	      paged; /* base is a user VA, raw is the load buffer */
	struct vm_file_seg file_segs[8];
	int	      nfile_segs;
};

__BEGIN_EXTERN_C__

int exec_read(struct exec_ctx* ctx, off_t offset, void* buffer, size_t size);
int exec_region(struct exec_ctx* ctx, size_t span);
void* exec_ptr(struct exec_ctx* ctx, void* va);
void  exec_write(struct exec_ctx* ctx, void* va, const void* src, size_t size);

int exec_elf_load(struct exec_ctx* ctx);

void   _exec_jump(void* frame, void* entry, int argc, char** argv);
void   _exec_start(void* stack, void* top, void* entry, int argc, char** argv, char** envp, void* frame_anchor, void* auxv);
size_t _exec_trampoline_size(void);

extern const int _exec_elf_machine;
int		 _exec_elf_reloc(unsigned int type, unsigned int* loc, paddr_t bias, paddr_t P, paddr_t S, paddr_t addend, int rela);

__END_EXTERN_C__

#endif
