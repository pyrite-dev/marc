#include <sys/exec.h>
#include <sys/proc.h>
#include <sys/sched.h>
#include <sys/errno.h>
#include <sys/file.h>
#include <sys/types.h>
#include <sys/uaccess.h>
#include <sys/uio.h>
#include <sys/vfs.h>
#include <sys/elf.h>
#include <sys/swap.h>
#include <sys/vm.h>
#include <sys/panic.h>
#include <sys/cons.h>

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define EXEC_STACK_SIZE	      (32 * 1024)
#define EXEC_MAX_ARGS	      ARG_MAX / sizeof(char*)
#define EXEC_ARG_BYTES	      4096
#define EXEC_MAX_ENV	      32
#define EXEC_ENV_BYTES	      1024
#define EXEC_SCRIPT_LINE      256
#define EXEC_MAX_SCRIPT_DEPTH 4

int exec_read(struct exec_ctx* ctx, off_t offset, void* buffer, size_t size) {
	while(size > 0) {
		struct iovec iov;
		struct uio   uio;
		int	     error;
		size_t	     chunk = size;

		if(ctx->paged) {
			size_t room = VM_PAGE_SIZE - ((unsigned int)buffer & VM_PAGE_MASK);
			if(chunk > room) chunk = room;
		}

		iov.iov_base = exec_ptr(ctx, buffer);
		if(iov.iov_base == NULL) return -ENOMEM;
		iov.iov_len = chunk;

		error = uio_init(&uio, &iov, 1, offset, UIO_READ, UIO_SYSSPACE);
		if(error != 0) return -error;

		error = ctx->vnode->ops->read(ctx->vnode, &uio);
		if(error != 0) return -error;
		if(uio.uio_resid != 0) return -EIO;

		buffer = (char*)buffer + chunk;
		offset += chunk;
		size -= chunk;
	}

	return 0;
}

int exec_write(struct exec_ctx* ctx, void* va, const void* src, size_t size) {
	while(size > 0) {
		size_t chunk = size;
		void*  dst;

		if(ctx->paged) {
			size_t room = VM_PAGE_SIZE - ((unsigned int)va & VM_PAGE_MASK);
			if(chunk > room) chunk = room;
		}
		dst = exec_ptr(ctx, va);
		if(dst == NULL) return -ENOMEM;
		memcpy(dst, src, chunk);
		va  = (char*)va + chunk;
		src = (const char*)src + chunk;
		size -= chunk;
	}
	return 0;
}

void* exec_ptr(struct exec_ctx* ctx, void* va) {
	if(ctx->paged && (unsigned int)va >= VM_IMAGE_BASE && (unsigned int)va < VM_IMAGE_BASE + ctx->span + VM_PAGE_SIZE) {
		unsigned int off = (unsigned int)va - VM_IMAGE_BASE;
		unsigned int idx = off >> VM_PAGE_SHIFT;

		if(ctx->raw_pages[idx] == 0) {
			void* page = vm_phys_alloc_page_pressure();
			if(page == NULL) return NULL;
			ctx->raw_pages[idx] = (unsigned int)page;
		}
		return (char*)ctx->raw_pages[idx] + (off & VM_PAGE_MASK);
	}
	return va;
}

static void exec_raw_free(struct exec_ctx* ctx) {
	int i;
	for(i = 0; i < ctx->nfile_segs; i++) vnode_put(ctx->file_segs[i].vnode);
	ctx->nfile_segs = 0;
	if(ctx->raw_pages != NULL) {
		for(i = 0; i < ctx->raw_npages; i++) {
			if(ctx->raw_pages[i] != 0) vm_phys_free_page((void*)ctx->raw_pages[i]);
		}
		free(ctx->raw_pages);
		ctx->raw_pages	= NULL;
		ctx->raw_npages = 0;
	}
	if(ctx->raw == NULL) return;
	if(ctx->slot) {
		proc_swap_slot_release(proc_current(), ctx->raw);
		ctx->slot = 0;
	} else {
		free(ctx->raw);
	}
	ctx->raw = NULL;
}

int exec_region(struct exec_ctx* ctx, size_t span) {
	if(vm_paged_possible()) {
		ctx->paged	= 1;
		ctx->slot	= 0;
		ctx->span	= span;
		ctx->raw_size	= span + VM_PAGE_SIZE;
		ctx->raw_npages = (int)((ctx->raw_size + VM_PAGE_MASK) >> VM_PAGE_SHIFT);
		ctx->raw_pages	= vm_malloc_pressure(sizeof(unsigned int) * ctx->raw_npages);
		if(ctx->raw_pages == NULL) return -ENOMEM;
		memset(ctx->raw_pages, 0, sizeof(unsigned int) * ctx->raw_npages);
		ctx->base = (void*)VM_IMAGE_BASE;
		return 0;
	}
	ctx->raw_size = span + EXEC_STACK_SIZE + 15;
	ctx->slot     = 0;
	ctx->raw      = NULL;
	if(swap_low_memory()) {
		ctx->raw = proc_swap_slot_reserve(proc_current(), ctx->raw_size);
		if(ctx->raw != NULL) ctx->slot = 1;
	}
	if(ctx->raw == NULL) ctx->raw = vm_malloc_pressure(ctx->raw_size);
	while(ctx->raw == NULL && proc_swap_pressure() > 0) {
		ctx->raw = vm_malloc_pressure(ctx->raw_size);
		if(ctx->raw == NULL) {
			ctx->raw = proc_swap_slot_reserve(proc_current(), ctx->raw_size);
			if(ctx->raw != NULL) ctx->slot = 1;
		}
	}
	if(ctx->raw == NULL) {
		ctx->raw = proc_swap_slot_reserve(proc_current(), ctx->raw_size);
		if(ctx->raw != NULL) ctx->slot = 1;
	}
	if(ctx->raw == NULL) return -ENOMEM;

	ctx->base = (void*)(((paddr_t)ctx->raw + 15) & ~(paddr_t)15);
	ctx->span = span;

	memset(ctx->raw, 0, ctx->raw_size);

	return 0;
}

static int (*const exec_backends[])(struct exec_ctx*) = {
    exec_elf_load,
    NULL,
};

static int exec_script(struct vnode* vnode, char* pathbuf, size_t pathbuf_size, int* argcp, char** kargv, char** argbufp, size_t* argbytesp) {
	struct iovec iov;
	struct uio   uio;
	char	     line[EXEC_SCRIPT_LINE];
	char*	     newargv[EXEC_MAX_ARGS + 1];
	char*	     newbuf;
	char*	     p;
	char*	     interp;
	char*	     optarg;
	char*	     end;
	size_t	     n;
	size_t	     bytes;
	int	     argc;
	int	     newargc;
	int	     i;
	int	     error;

	iov.iov_base = line;
	iov.iov_len  = sizeof(line) - 1;

	error = uio_init(&uio, &iov, 1, 0, UIO_READ, UIO_SYSSPACE);
	if(error != 0) return -error;

	error = vnode->ops->read(vnode, &uio);
	if(error != 0) return -error;

	n = sizeof(line) - 1 - uio.uio_resid;
	if(n < 2 || line[0] != '#' || line[1] != '!') return -ENOEXEC;

	end = memchr(line, '\n', n);
	if(end == NULL) {
		if(n == sizeof(line) - 1) return -ENOEXEC;
		end = line + n;
	}
	*end = '\0';
	if(end > line && end[-1] == '\r') end[-1] = '\0';

	p = line + 2;
	while(*p == ' ' || *p == '\t') p++;
	interp = p;
	while(*p != '\0' && *p != ' ' && *p != '\t') p++;
	if(p == interp) return -ENOEXEC;
	if(*p != '\0') *p++ = '\0';

	while(*p == ' ' || *p == '\t') p++;
	optarg = p;
	end    = p + strlen(p);
	while(end > optarg && (end[-1] == ' ' || end[-1] == '\t')) *--end = '\0';
	if(*optarg == '\0') optarg = NULL;

	if(strlen(interp) >= pathbuf_size) return -ENAMETOOLONG;

	argc	= *argcp;
	newargc = 2 + (optarg != NULL) + (argc > 0 ? argc - 1 : 0);
	if(newargc > EXEC_MAX_ARGS) return -E2BIG;

	newbuf = vm_malloc_pressure(EXEC_ARG_BYTES);
	if(newbuf == NULL) return -ENOMEM;

	bytes	   = 0;
	i	   = 0;
	newargv[i] = newbuf + bytes;
	bytes += strlen(interp) + 1;
	strcpy(newargv[i++], interp);
	if(optarg != NULL) {
		newargv[i] = newbuf + bytes;
		bytes += strlen(optarg) + 1;
		strcpy(newargv[i++], optarg);
	}
	newargv[i] = newbuf + bytes;
	bytes += strlen(pathbuf) + 1;
	strcpy(newargv[i++], pathbuf);
	for(argc = argc > 0 ? 1 : 0; argc < *argcp; argc++) {
		newargv[i] = newbuf + bytes;
		bytes += strlen(kargv[argc]) + 1;
		if(bytes > EXEC_ARG_BYTES) {
			free(newbuf);
			return -E2BIG;
		}
		strcpy(newargv[i++], kargv[argc]);
	}
	if(bytes > EXEC_ARG_BYTES) {
		free(newbuf);
		return -E2BIG;
	}

	strcpy(pathbuf, interp);
	memcpy(kargv, newargv, sizeof(char*) * newargc);
	*argcp = newargc;
	free(*argbufp);
	*argbufp   = newbuf;
	*argbytesp = bytes;

	return 0;
}

int sys_exec(const char* path, char* const* argv, char* const* envp) {
	struct exec_ctx ctx;
	struct stat	estat;
	struct vnode*	vnode;
	proc_t*		proc;
	thread_t*	thread;
	char		pathbuf[128];
	char*		kargv[EXEC_MAX_ARGS + 1];
	char*		kenvp[EXEC_MAX_ENV + 1];
	char*		argbuf;
	char*		envbuf;
	char*		stack_lo;
	char*		strings;
	char**		new_argv;
	char**		new_envp;
	unsigned int*	new_auxv;
	pmap_t		old_pmap;
	pmap_t		new_pmap;
	size_t		argbytes;
	size_t		envbytes;
	int		argc;
	int		envc;
	int		depth;
	int		i;
	int		error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;
	thread = thread_current();

	error = copyinstr(pathbuf, path, sizeof(pathbuf), NULL);
	if(error != 0) return -error;

	argc	 = 0;
	argbytes = 0;
	argbuf	 = NULL;
	envc	 = 0;
	envbytes = 0;
	envbuf	 = NULL;
	if(argv != NULL) {
		argbuf = vm_malloc_pressure(EXEC_ARG_BYTES);
		if(argbuf == NULL) return -ENOMEM;

		for(;;) {
			char*  uptr;
			size_t len;

			error = copyin(&uptr, &argv[argc], sizeof(char*));
			if(error != 0) goto out_args;
			if(uptr == NULL) break;
			if(argc >= EXEC_MAX_ARGS) {
				error = E2BIG;
				goto out_args;
			}

			error = copyinstr(argbuf + argbytes, uptr, EXEC_ARG_BYTES - argbytes, &len);
			if(error == ENAMETOOLONG) error = E2BIG;
			if(error != 0) goto out_args;

			kargv[argc] = argbuf + argbytes;
			argbytes += len;
			argc++;
		}
	}

	if(envp != NULL) {
		envbuf = vm_malloc_pressure(EXEC_ENV_BYTES);
		if(envbuf == NULL) {
			error = ENOMEM;
			goto out_args;
		}

		for(;;) {
			char*  uptr;
			size_t len;

			error = copyin(&uptr, &envp[envc], sizeof(char*));
			if(error != 0) goto out_args;
			if(uptr == NULL) break;
			if(envc >= EXEC_MAX_ENV) {
				error = E2BIG;
				goto out_args;
			}

			error = copyinstr(envbuf + envbytes, uptr, EXEC_ENV_BYTES - envbytes, &len);
			if(error == ENAMETOOLONG) error = E2BIG;
			if(error != 0) goto out_args;

			kenvp[envc] = envbuf + envbytes;
			envbytes += len;
			envc++;
		}
	}

	depth = 0;
	for(;;) {
		error = vfs_lookup(pathbuf, &vnode);
		if(error != 0) {
			free(argbuf);
			free(envbuf);
			return -error;
		}

		if(vnode->type != VNODE_REG || vnode->ops == NULL || vnode->ops->read == NULL) {
			vnode_put(vnode);
			free(argbuf);
			free(envbuf);
			return -ENOEXEC;
		}

		{
			struct stat stat;

			error = vnode_stat(vnode, &stat);
			if(error != 0) {
				vnode_put(vnode);
				free(argbuf);
				free(envbuf);
				return -error;
			}

			estat = stat;

			if(!perm_allowed(proc, &stat, PERM_EXEC, 0)) {
				vnode_put(vnode);
				free(argbuf);
				free(envbuf);
				return -EACCES;
			}
		}

		memset(&ctx, 0, sizeof(ctx));
		ctx.vnode = vnode;

		error = -ENOEXEC;
		for(i = 0; exec_backends[i] != NULL; i++) {
			error = exec_backends[i](&ctx);
			if(error != -ENOEXEC) break;
		}

		if(error == 0) {
			vnode_put(vnode);
			break;
		}

		if(error == -ENOEXEC) {
			error = exec_script(vnode, pathbuf, sizeof(pathbuf), &argc, kargv, &argbuf, &argbytes);
			vnode_put(vnode);
			if(error == 0) {
				exec_raw_free(&ctx);
				if(depth >= EXEC_MAX_SCRIPT_DEPTH) {
					free(argbuf);
					free(envbuf);
					return -ELOOP;
				}
				depth++;
				continue;
			}
		} else {
			vnode_put(vnode);
		}

		exec_raw_free(&ctx);
		free(argbuf);
		free(envbuf);
		return error;
	}

	stack_lo = ctx.paged ? (char*)(VM_STACK_TOP - 65536 - EXEC_STACK_SIZE) : (char*)ctx.base + ctx.span;

	{
		size_t argv_size = sizeof(char*) * (argc + 1);
		size_t envp_size = sizeof(char*) * (envc + 1);
		size_t top	 = (size_t)stack_lo + EXEC_STACK_SIZE - _exec_trampoline_size();
		char*  p;

		if(ctx.dynamic) {
			unsigned int auxv_pairs = 7;
			unsigned int auxbytes	= auxv_pairs * 2 * sizeof(unsigned int);

			p = (char*)top;
			p -= argbytes + envbytes;
			strings = p;
			p -= auxbytes;
			p	 = (char*)((paddr_t)p & ~(paddr_t)(sizeof(unsigned int) - 1));
			new_auxv = (unsigned int*)p;
			p -= envp_size;
			new_envp = (char**)p;
			p -= argv_size;
			new_argv = (char**)p;

		} else {
			strings	 = (char*)top - argbytes - envbytes;
			new_argv = (char**)((paddr_t)(strings - argv_size) & ~(paddr_t)(sizeof(char*) - 1));
			new_envp = new_argv - (envc + 1);
			new_auxv = NULL;
		}
	}
	new_pmap = pmap_create();
	if(new_pmap == NULL) {
		exec_raw_free(&ctx);
		free(argbuf);
		free(envbuf);
		return -ENOMEM;
	}

	if(!ctx.paged && pmap_map_user(new_pmap, ctx.raw, ctx.raw_size) != 0) {
		pmap_destroy(new_pmap);
		exec_raw_free(&ctx);
		free(argbuf);
		free(envbuf);
		return -ENOMEM;
	}

	file_close_cloexec(proc);
	{
		int paged_old = vm_image_owned(proc);
		if(paged_old) proc->image = NULL;
	}

	sched_preempt_disable();
	proc_hchunk_free_all(proc);
	if(proc->group != NULL) proc_group_leave(proc);
	sched_preempt_enable();

	if(ctx.slot && proc_swap_slot_commit_exec(proc, ctx.raw, ctx.raw_size) != 0) {
		pmap_destroy(new_pmap);
		exec_raw_free(&ctx);
		free(argbuf);
		free(envbuf);
		return -ENOMEM;
	}
	ctx.slot = 0;

	if(proc->old_image != NULL) free(proc->old_image);
	proc->old_image = NULL;
	if(proc->image != NULL) {
		proc->old_image = proc->image;
	} else if(proc->stack != NULL) {
		proc->old_image = proc->stack;
		proc->stack	= NULL;
	}

	old_pmap   = proc->pmap;
	proc->pmap = new_pmap;
	if(ctx.paged) {
		if(vm_exec_setup(proc, ctx.raw_pages, ctx.span, ctx.file_segs, ctx.nfile_segs) != 0) panic("vm_exec_setup");
		exec_raw_free(&ctx);
		proc->image	 = ctx.base;
		proc->image_size = ctx.span;
	} else {
		proc->image	 = ctx.raw;
		proc->image_size = ctx.raw_size;
	}

	proc->brk      = ctx.paged ? (char*)ctx.base + ctx.span : stack_lo;
	proc->brk_base = proc->brk;
	proc->brk_max  = proc->brk;

	thread->stack_base = stack_lo;
	thread->stack_size = EXEC_STACK_SIZE;

	for(i = 1; i < NSIG; i++) {
		if(proc->sighand[i] != SIG_IGN) proc->sighand[i] = SIG_DFL;
		proc->sighand_mask[i]  = 0;
		proc->sighand_flags[i] = 0;
	}

	proc->sig_pending = 0;
	proc->sig_active  = 0;
	proc->sigsusp	  = 0;

	if(estat.st_mode & S_ISUID) proc->euid = estat.st_uid;
	if(estat.st_mode & S_ISGID) proc->egid = estat.st_gid;

	proc->suid = proc->euid;
	proc->sgid = proc->egid;

	{
		const char* base = strrchr(pathbuf, '/');
		size_t	    len;

		base = base != NULL ? base + 1 : pathbuf;
		len  = strlen(base);
		if(len >= sizeof(proc->cmdname)) len = sizeof(proc->cmdname) - 1;
		memcpy(proc->cmdname, base, len);
		proc->cmdname[len] = '\0';
	}

	proc_vfork_done(proc);

	_thread_fpu_reset(thread);
	_thread_fpu_restore(thread);

	if(ctx.paged) {
		unsigned int anchor = (unsigned int)(ctx.dynamic ? (void*)new_argv : (void*)new_envp);
		unsigned int lo	    = (((anchor & ~7U) - 5 * sizeof(unsigned int)) & ~0xfffU);
		unsigned int hi	    = ((unsigned int)stack_lo + EXEC_STACK_SIZE + 0xfffU) & ~0xfffU;
		unsigned int va;

		for(va = lo; va < hi; va += 0x1000) {
			if(vm_fault(proc, va, 1) != 0) panic("exec stack fault");
		}
	}

	pmap_activate(proc->pmap);
	{
		char* p = strings;
		int   j;
		if(ctx.dynamic) {
			unsigned int* auxp = new_auxv;
			*auxp++		   = ELF_AT_PHDR;
			*auxp++		   = (unsigned int)(paddr_t)ctx.phdr;
			*auxp++		   = ELF_AT_PHENT;
			*auxp++		   = ctx.phentsize;
			*auxp++		   = ELF_AT_PHNUM;
			*auxp++		   = ctx.phnum;
			*auxp++		   = ELF_AT_BASE;
			*auxp++		   = (unsigned int)(paddr_t)ctx.interp_base;
			*auxp++		   = ELF_AT_ENTRY;
			*auxp++		   = (unsigned int)(paddr_t)ctx.main_entry;
			*auxp++		   = ELF_AT_PAGESZ;
			*auxp++		   = 4096;
			*auxp++		   = ELF_AT_NULL;
			*auxp++		   = 0;
		}
		for(j = 0; j < argc; j++) {
			size_t len = strlen(kargv[j]) + 1;
			memcpy(p, kargv[j], len);
			new_argv[j] = p;
			p += len;
		}
		new_argv[argc] = NULL;
		for(j = 0; j < envc; j++) {
			size_t len = strlen(kenvp[j]) + 1;
			memcpy(p, kenvp[j], len);
			new_envp[j] = p;
			p += len;
		}
		new_envp[envc] = NULL;
	}
	free(argbuf);
	free(envbuf);
	if(old_pmap != NULL && old_pmap != pmap_kernel()) pmap_destroy(old_pmap);

	_exec_start(stack_lo, stack_lo + EXEC_STACK_SIZE, ctx.entry, argc, new_argv, new_envp, ctx.dynamic ? (void*)new_argv : (void*)new_envp, ctx.dynamic ? (void*)new_auxv : NULL);

	return -ENOEXEC;

out_args:
	free(argbuf);
	free(envbuf);
	return -error;
}
