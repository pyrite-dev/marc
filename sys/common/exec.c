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

#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define EXEC_STACK_SIZE	      (64 * 1024)
#define EXEC_MAX_ARGS	      ARG_MAX / sizeof(char*)
#define EXEC_ARG_BYTES	      4096
#define EXEC_MAX_ENV	      32
#define EXEC_ENV_BYTES	      1024
#define EXEC_SCRIPT_LINE      256
#define EXEC_MAX_SCRIPT_DEPTH 4

int exec_read(struct exec_ctx* ctx, off_t offset, void* buffer, size_t size) {
	struct iovec iov;
	struct uio   uio;
	int	     error;

	if(size == 0) return 0;

	iov.iov_base = buffer;
	iov.iov_len  = size;

	error = uio_init(&uio, &iov, 1, offset, UIO_READ, UIO_SYSSPACE);
	if(error != 0) return -error;

	error = ctx->vnode->ops->read(ctx->vnode, &uio);
	if(error != 0) return -error;
	if(uio.uio_resid != 0) return -EIO;

	return 0;
}

static void exec_raw_free(struct exec_ctx* ctx) {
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
	ctx->raw_size = span + EXEC_STACK_SIZE + 15;
	ctx->slot     = 0;
	ctx->raw      = NULL;
	if(swap_low_memory()) {
		ctx->raw = proc_swap_slot_reserve(proc_current(), ctx->raw_size);
		if(ctx->raw != NULL) ctx->slot = 1;
	}
	if(ctx->raw == NULL) ctx->raw = malloc(ctx->raw_size);
	while(ctx->raw == NULL && proc_swap_pressure() > 0) {
		ctx->raw = malloc(ctx->raw_size);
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

	newbuf = malloc(EXEC_ARG_BYTES);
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
		argbuf = malloc(EXEC_ARG_BYTES);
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
		envbuf = malloc(EXEC_ENV_BYTES);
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

	stack_lo = (char*)ctx.base + ctx.span;

	{
		size_t argv_size = sizeof(char*) * (argc + 1);
		size_t envp_size = sizeof(char*) * (envc + 1);
		size_t top	 = (size_t)stack_lo + EXEC_STACK_SIZE - _exec_trampoline_size();
		char*  p;

		if(ctx.dynamic) {
			unsigned int  auxv_pairs = 7;
			unsigned int  auxbytes	 = auxv_pairs * 2 * sizeof(unsigned int);
			unsigned int* auxp;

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

			auxp = new_auxv;

			*auxp++ = ELF_AT_PHDR;
			*auxp++ = (unsigned int)(paddr_t)ctx.phdr;
			*auxp++ = ELF_AT_PHENT;
			*auxp++ = ctx.phentsize;
			*auxp++ = ELF_AT_PHNUM;
			*auxp++ = ctx.phnum;
			*auxp++ = ELF_AT_BASE;
			*auxp++ = (unsigned int)(paddr_t)ctx.interp_base;
			*auxp++ = ELF_AT_ENTRY;
			*auxp++ = (unsigned int)(paddr_t)ctx.main_entry;
			*auxp++ = ELF_AT_PAGESZ;
			*auxp++ = 4096;
			*auxp++ = ELF_AT_NULL;
			*auxp++ = 0;

		} else {
			strings	 = (char*)top - argbytes - envbytes;
			new_argv = (char**)((paddr_t)(strings - argv_size) & ~(paddr_t)(sizeof(char*) - 1));
			new_envp = new_argv - (envc + 1);
			new_auxv = NULL;
		}

		p = strings;

		for(i = 0; i < argc; i++) {
			size_t len = strlen(kargv[i]) + 1;

			memcpy(p, kargv[i], len);
			new_argv[i] = p;
			p += len;
		}
		new_argv[argc] = NULL;

		for(i = 0; i < envc; i++) {
			size_t len = strlen(kenvp[i]) + 1;

			memcpy(p, kenvp[i], len);
			new_envp[i] = p;
			p += len;
		}
		new_envp[envc] = NULL;
	}

	new_pmap = pmap_create();
	if(new_pmap == NULL) {
		exec_raw_free(&ctx);
		free(argbuf);
		free(envbuf);
		return -ENOMEM;
	}

	if(pmap_map_user(new_pmap, ctx.raw, ctx.raw_size) != 0) {
		pmap_destroy(new_pmap);
		exec_raw_free(&ctx);
		free(argbuf);
		free(envbuf);
		return -ENOMEM;
	}

	file_close_cloexec(proc);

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

	old_pmap	 = proc->pmap;
	proc->pmap	 = new_pmap;
	proc->image	 = ctx.raw;
	proc->image_size = ctx.raw_size;

	proc->brk      = stack_lo;
	proc->brk_base = stack_lo;
	proc->brk_max  = stack_lo;

	thread->stack_base = stack_lo;
	thread->stack_size = EXEC_STACK_SIZE;

	free(argbuf);
	free(envbuf);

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

	proc_vfork_done(proc);

	_thread_fpu_reset(thread);
	_thread_fpu_restore(thread);

	pmap_activate(proc->pmap);
	if(old_pmap != NULL && old_pmap != pmap_kernel()) pmap_destroy(old_pmap);

	_exec_start(stack_lo, stack_lo + EXEC_STACK_SIZE, ctx.entry, argc, new_argv, new_envp, ctx.dynamic ? (void*)new_argv : (void*)new_envp, ctx.dynamic ? (void*)new_auxv : NULL);

	return -ENOEXEC;

out_args:
	free(argbuf);
	free(envbuf);
	return -error;
}
