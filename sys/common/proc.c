#include <sys/proc.h>
#include <sys/device.h>
#include <sys/errno.h>
#include <sys/syscall.h>
#include <sys/file.h>
#include <sys/sched.h>
#include <sys/spinlock.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/uaccess.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <sys/clone.h>

#include <stddef.h>
#include <string.h>
#include <stdlib.h>

#define KSTACK_SIZE 8192

#define PROC_STACK_SIZE KSTACK_SIZE

static spinlock_t   proc_lock;
static proc_t*	    proc_list;
static pid_t	    proc_nextpid;
static unsigned int proc_nexttid;

static void signal_post_locked(proc_t* proc, int sig);

void proc_init(void) {
	spinlock_init(&proc_lock);

	proc_list    = NULL;
	proc_nextpid = 1;
	proc_nexttid = 1;
}

proc_t* proc_current(void) {
	thread_t* thread = thread_current();

	if(thread == NULL) return NULL;

	return thread->proc;
}

static proc_t* proc_alloc(void) {
	proc_t* proc;
	int	i;

	proc = malloc(sizeof(*proc));
	if(proc == NULL) return NULL;

	memset(proc, 0, sizeof(*proc));

	waiter_init(&proc->childwait);
	waiter_init(&proc->vforkwait);
	waiter_init(&proc->stopwait);
	waiter_init(&proc->sigwait);

	proc->state = PROC_ALIVE;
	proc->umask = 022;
	proc->nice  = 0;
	proc->ctty  = DEVICE_ERROR;
	strcpy(proc->cwd, "/");
	strcpy(proc->root, "/");

	for(i = 0; i < RLIM_NLIMITS; i++) {
		proc->rlimit[i].rlim_cur = RLIM_INFINITY;
		proc->rlimit[i].rlim_max = RLIM_INFINITY;
	}

	proc->rlimit[RLIMIT_NOFILE].rlim_cur = NFILE;
	proc->rlimit[RLIMIT_NOFILE].rlim_max = NFILE;

	proc->pmap = pmap_kernel();

	return proc;
}

static void proc_insert(proc_t* proc) {
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&proc_lock);

	proc->pid = proc_nextpid++;
	if(proc->pgid == 0) proc->pgid = proc->pid;
	if(proc->sid == 0) proc->sid = proc->pid;
	proc->next = proc_list;
	proc_list  = proc;

	spinlock_unlock_irqrestore(&proc_lock, flags);
}

static int proc_threads_dead(proc_t* proc) {
	thread_t* thread;

	if(proc->thread != NULL && proc->thread->state != THREAD_GONE) return 0;
	for(thread = proc->threads; thread != NULL; thread = thread->proc_next) {
		if(thread->state != THREAD_GONE) return 0;
	}
	return 1;
}

static void proc_free(proc_t* proc) {
	thread_t* thread;
	thread_t* next;

	sched_preempt_disable();
	proc_hchunk_free_all(proc);
	if(proc->group != NULL) {
		proc_group_leave(proc);
	} else if(proc->image != NULL) {
		free(proc->image);
	}
	sched_preempt_enable();
	if(proc->old_image != NULL) free(proc->old_image);
	if(proc->stack != NULL) free(proc->stack);
	if(proc->pmap != NULL && proc->pmap != pmap_kernel()) pmap_destroy(proc->pmap);
	if(proc->thread != NULL) {
		if(proc->thread->kstack_base != NULL) free(proc->thread->kstack_base);
		_thread_fpu_free(proc->thread);
	}
	free(proc->thread);
	for(thread = proc->threads; thread != NULL; thread = next) {
		next = thread->proc_next;
		if(thread->kstack_base != NULL) free(thread->kstack_base);
		_thread_fpu_free(thread);
		free(thread);
	}
	free(proc);
}

static void proc_free_list(proc_t* list) {
	while(list != NULL) {
		proc_t* next = list->next;

		proc_free(list);

		list = next;
	}
}

static void proc_sweep(void) {
	proc_t*	     dead = NULL;
	proc_t**     link;
	intr_flags_t flags;
	thread_t*    current = thread_current();

	flags = spinlock_lock_irqsave(&proc_lock);

	for(link = &proc_list; *link != NULL;) {
		proc_t* proc = *link;

		if(proc->parent == NULL && proc->state == PROC_ZOMBIE && proc->thread != current && proc->thread->state == THREAD_GONE) {
			*link	   = proc->next;
			proc->next = dead;
			dead	   = proc;
		} else {
			link = &proc->next;
		}
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	proc_free_list(dead);
}

proc_t* proc_adopt(void) {
	thread_t* thread = thread_current();
	proc_t*	  proc;

	if(thread == NULL) return NULL;
	if(thread->proc != NULL) return thread->proc;

	proc = proc_alloc();
	if(proc == NULL) return NULL;

	thread->kstack_base = malloc(KSTACK_SIZE);
	if(thread->kstack_base == NULL) {
		free(proc);
		return NULL;
	}
	thread->kstack_size = KSTACK_SIZE;

	proc->parent = NULL;
	proc->thread = thread;

	thread->proc = proc;

	proc_insert(proc);

	return proc;
}

proc_t* proc_spawn(void (*entry)(void*), void* arg) {
	proc_t*	  proc;
	thread_t* thread;
	void*	  stack;

	proc_sweep();

	proc = proc_alloc();
	if(proc == NULL) return NULL;

	thread = malloc(sizeof(*thread));
	if(thread == NULL) {
		free(proc);
		return NULL;
	}
	memset(thread, 0, sizeof(*thread));

	stack = malloc(PROC_STACK_SIZE);
	if(stack == NULL) {
		free(thread);
		free(proc);
		return NULL;
	}

	if(thread_init(thread, stack, PROC_STACK_SIZE, entry, arg) != 0) {
		free(stack);
		free(thread);
		free(proc);
		return NULL;
	}

	thread->kstack_base = malloc(KSTACK_SIZE);
	if(thread->kstack_base == NULL) {
		free(stack);
		free(thread);
		free(proc);
		return NULL;
	}
	thread->kstack_size = KSTACK_SIZE;

	proc->parent = proc_current();
	proc->thread = thread;
	proc->stack  = stack;

	thread->proc = proc;

	proc_insert(proc);

	sched_add(thread);

	return proc;
}

void proc_exit(int status) {
	thread_t*    thread = thread_current();
	proc_t*	     proc   = thread->proc;
	proc_t*	     parent;
	proc_t*	     dead = NULL;
	int	     vfork;
	proc_t**     link;
	intr_flags_t flags;

	file_close_proc(proc);

	flags = spinlock_lock_irqsave(&proc_lock);

	proc->status = status;
	proc->state  = PROC_ZOMBIE;
	parent	     = proc->parent;
	vfork	     = proc->vfork;
	proc->vfork  = 0;

	if(proc->group != NULL && proc->group->resident == proc) proc->group->resident = NULL;

	for(link = &proc_list; *link != NULL;) {
		proc_t* child = *link;

		if(child->parent == proc) {
			child->parent = NULL;

			if(child->state == PROC_ZOMBIE && child->thread->state == THREAD_GONE && child->thread != thread) {
				*link	    = child->next;
				child->next = dead;
				dead	    = child;
				continue;
			}
		}

		link = &child->next;
	}

	{
		thread_t* t;

		for(t = proc->threads; t != NULL; t = t->proc_next) {
			if(t != thread) sched_kill_thread(t);
		}
		if(proc->thread != NULL && proc->thread != thread) sched_kill_thread(proc->thread);
	}

	if(parent != NULL) {
		waiter_wakeup(&parent->childwait);
		signal_post_locked(parent, SIGCHLD);
		waiter_wakeup(&parent->sigwait);
		if(parent->thread != NULL) sched_wakeup(parent->thread);
	}
	if(vfork) {
		if(parent != NULL) {
			_vfork_restore(&proc->vfork_ctx, &proc->vfork_thread_ctx);
			parent->thread->context = proc->vfork_thread_ctx;
		}
		waiter_wakeup(&proc->vforkwait);
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	proc_free_list(dead);

	thread_exit();

	while(1);
}

static void thread_clear_child_tid(thread_t* thread) {
	void* tidptr;

	if(thread == NULL || thread->clear_child_tid == NULL) return;

	tidptr			= thread->clear_child_tid;
	thread->clear_child_tid = NULL;

	{
		int zero = 0;
		if(copyout(tidptr, &zero, sizeof(zero)) == 0)
			futex_wake_user((unsigned int)tidptr, 1);
	}
}

int sys_clone(struct iregs* iregs, unsigned long flags, void* stack, int* parent_tid, int* child_tid, unsigned long tls) {
	proc_t*	     proc    = proc_current();
	thread_t*    current = thread_current();
	thread_t*    thread;
	intr_flags_t pflags;
	int	     tid;
	int	     error;

	if(iregs == NULL || proc == NULL || current == NULL) return -ESRCH;

	if(!(flags & CLONE_VM)) {
		if(flags & (CLONE_THREAD | CLONE_SETTLS | CLONE_PARENT_SETTID |
			    CLONE_CHILD_SETTID | CLONE_CHILD_CLEARTID)) return -EINVAL;
		return sys_fork(iregs);
	}

	if(!(flags & CLONE_THREAD) || proc->image == NULL) return -EINVAL;
	if(stack == NULL) return -EINVAL;

	thread = malloc(sizeof(*thread));
	if(thread == NULL) return -ENOMEM;
	memset(thread, 0, sizeof(*thread));

	thread->state	 = THREAD_WAITING;
	thread->quantum	 = SCHED_QUANTUM;
	thread->proc	 = proc;
	thread->tls_base = (flags & CLONE_SETTLS) ? (unsigned int)tls : current->tls_base;

	thread->kstack_base = malloc(KSTACK_SIZE);
	if(thread->kstack_base == NULL) {
		free(thread);
		return -ENOMEM;
	}
	thread->kstack_size = KSTACK_SIZE;

	if(_thread_fpu_inherit(thread, current) != 0) {
		free(thread->kstack_base);
		free(thread);
		return -ENOMEM;
	}

	error = _clone_context(thread, iregs, stack);
	if(error != 0) {
		_thread_fpu_free(thread);
		free(thread->kstack_base);
		free(thread);
		return error;
	}

	if(flags & CLONE_CHILD_CLEARTID) thread->clear_child_tid = (void*)child_tid;

	pflags = spinlock_lock_irqsave(&proc_lock);
	tid    = (int)proc_nexttid++;
	spinlock_unlock_irqrestore(&proc_lock, pflags);
	thread->tid = (unsigned int)tid;

	if((flags & CLONE_PARENT_SETTID) && parent_tid != NULL) {
		error = copyout(parent_tid, &tid, sizeof(tid));
		if(error != 0) {
			_thread_fpu_free(thread);
			free(thread->kstack_base);
			free(thread);
			return -error;
		}
	}

	if((flags & CLONE_CHILD_SETTID) && child_tid != NULL) {
		error = copyout(child_tid, &tid, sizeof(tid));
		if(error != 0) {
			_thread_fpu_free(thread);
			free(thread->kstack_base);
			free(thread);
			return -error;
		}
	}

	pflags		  = spinlock_lock_irqsave(&proc_lock);
	thread->proc_next = proc->threads;
	proc->threads	  = thread;
	spinlock_unlock_irqrestore(&proc_lock, pflags);

	sched_add(thread);

	return tid;
}

int sys_set_thread_area(unsigned int base) {
	thread_t* thread = thread_current();

	if(thread == NULL) return -ESRCH;
	if(base != 0 && base >= VM_USER_TOP) return -EINVAL;

	thread->tls_base = base;
	_tls_activate(base);
	return 0;
}

int sys_get_thread_area(void) {
	thread_t* thread = thread_current();

	if(thread == NULL) return -ESRCH;
	return (int)thread->tls_base;
}

int sys_exit_group(int status) {
	if(proc_current() != NULL) proc_exit(status);

	thread_exit();

	return 0;
}

int sys_exit(int status) {
	proc_t*	     proc   = proc_current();
	thread_t*    thread = thread_current();
	thread_t*    t;
	intr_flags_t flags;
	int	     other = 0;

	if(proc == NULL) {
		thread_exit();
		return 0;
	}

	if(thread == NULL) return sys_exit_group(status);

	thread_clear_child_tid(thread);

	flags = spinlock_lock_irqsave(&proc_lock);
	if(proc->thread != NULL && proc->thread != thread && proc->thread->state != THREAD_DEAD && proc->thread->state != THREAD_GONE) other = 1;
	if(!other) {
		for(t = proc->threads; t != NULL; t = t->proc_next) {
			if(t != thread && t->state != THREAD_DEAD && t->state != THREAD_GONE) {
				other = 1;
				break;
			}
		}
	}
	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(!other) return sys_exit_group(status);

	thread_exit();
	return 0;
}

static int wait_common(pid_t target, int* status, int options, unsigned long* rticks) {
	proc_t*	     proc = proc_current();
	proc_t*	     zombie;
	proc_t*	     stopped;
	proc_t**     link;
	intr_flags_t flags;
	pid_t	     pid;
	int	     children;
	int	     stopst;

	if(proc == NULL) return -ECHILD;

	proc_sweep();

	flags = spinlock_lock_irqsave(&proc_lock);

	for(;;) {
		children = 0;
		zombie	 = NULL;
		stopped	 = NULL;

		for(link = &proc_list; *link != NULL; link = &(*link)->next) {
			proc_t* child = *link;

			if(child->parent != proc) continue;
			if(target > 0 && child->pid != target) continue;
			if(target == 0 && child->pgid != proc->pgid) continue;
			if(target < -1 && child->pgid != -target) continue;

			children = 1;

			if(child->state == PROC_ZOMBIE && proc_threads_dead(child)) {
				zombie = child;
				break;
			}

			if(stopped == NULL && child->state == PROC_STOPPED && (options & WUNTRACED) && !child->stop_reported) stopped = child;
		}

		if(zombie != NULL) {
			*link	     = zombie->next;
			zombie->next = NULL;

			proc->child_ticks += zombie->uticks;
			if(rticks != NULL) *rticks = zombie->uticks;

			break;
		}

		if(stopped != NULL) {
			stopped->stop_reported = 1;
			stopst		       = (stopped->stopsig << 8) | 0x7f;
			pid		       = stopped->pid;

			if(rticks != NULL) *rticks = stopped->uticks;

			spinlock_unlock_irqrestore(&proc_lock, flags);

			if(status != NULL) copyout(status, &stopst, sizeof(stopst));

			return pid;
		}

		if(signal_pending_eintr(proc)) {
			spinlock_unlock_irqrestore(&proc_lock, flags);
			return -EINTR;
		}

		if(!children) {
			spinlock_unlock_irqrestore(&proc_lock, flags);
			return -ECHILD;
		}

		if(options & WNOHANG) {
			spinlock_unlock_irqrestore(&proc_lock, flags);
			return 0;
		}

		waiter_sleep(&proc->childwait, &proc_lock, flags);
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(status != NULL) {
		int st = zombie->sigdeath != 0 ? zombie->sigdeath : zombie->status << 8;

		copyout(status, &st, sizeof(st));
	}

	pid = zombie->pid;

	proc_free(zombie);

	return pid;
}

int sys_wait(int* status) {
	return wait_common(-1, status, 0, NULL);
}

int sys_waitpid(pid_t pid, int* status, int options) {
	return wait_common(pid, status, options, NULL);
}

static void rusage_fill(struct rusage* ru, unsigned long ticks) {
	memset(ru, 0, sizeof(*ru));

	ru->ru_utime.tv_sec  = (time_t)(ticks / HZ);
	ru->ru_utime.tv_usec = (long)(ticks % HZ) * (1000000 / HZ);
}

static int wait_rusage(int r, struct rusage* rusage, unsigned long rticks) {
	if(r > 0 && rusage != NULL) {
		struct rusage ru;

		rusage_fill(&ru, rticks);
		copyout(rusage, &ru, sizeof(ru));
	}

	return r;
}

int sys_wait3(int* status, int options, struct rusage* rusage) {
	unsigned long rticks = 0;

	return wait_rusage(wait_common(-1, status, options, &rticks), rusage, rticks);
}

int sys_wait4(pid_t pid, int* status, int options, struct rusage* rusage) {
	unsigned long rticks = 0;

	return wait_rusage(wait_common(pid, status, options, &rticks), rusage, rticks);
}

int sys_brk(void* addr) {
	proc_t* proc = proc_current();

	if(proc == NULL || proc->brk_max == NULL) return -ENOMEM;

	if(addr == NULL) return (int)proc->brk;

	if((char*)addr < (char*)proc->brk_base || (char*)addr > (char*)proc->brk_max) return -ENOMEM;

	proc->brk = addr;

	return (int)proc->brk;
}

static swapblock_t* group_block_new(swapgroup_t* group, void* home, size_t size, int refs) {
	swapblock_t* block;

	block = malloc(sizeof(*block));
	if(block == NULL) return NULL;

	block->home   = home;
	block->size   = size;
	block->refs   = refs;
	block->next   = group->blocks;
	group->blocks = block;

	return block;
}

static void group_block_drop(swapgroup_t* group, swapblock_t* block) {
	swapblock_t** link;

	for(link = &group->blocks; *link != NULL; link = &(*link)->next) {
		if(*link == block) {
			*link = block->next;
			break;
		}
	}

	free(block);
}

static void group_block_release(swapgroup_t* group, swapblock_t* block) {
	swapblock_t** link;

	if(--block->refs > 0) return;

	for(link = &group->blocks; *link != NULL; link = &(*link)->next) {
		if(*link == block) {
			*link = block->next;
			break;
		}
	}

	free(block->home);
	free(block);
}

static memblock_t* memblock_new(swapblock_t* block) {
	memblock_t* mb;

	mb = malloc(sizeof(*mb));
	if(mb == NULL) return NULL;

	mb->arena = NULL;

	mb->block = block;
	mb->next  = NULL;

	return mb;
}

static void memblock_free(memblock_t* mb) {
	if(mb == NULL) return;

	free(mb->arena);
	free(mb);
}

static int proc_group_add_chunk(proc_t* proc, hchunk_t* chunk) {
	swapblock_t* block;
	memblock_t*  mb;

	block = group_block_new(proc->group, chunk->base, chunk->size, 1);
	if(block == NULL) return -1;

	mb = memblock_new(block);
	if(mb == NULL) {
		group_block_drop(proc->group, block);
		return -1;
	}

	mb->next	= proc->memblocks;
	proc->memblocks = mb;

	return 0;
}

static void proc_group_free_chunks(proc_t* proc) {
	memblock_t* mb;

	while((mb = proc->memblocks) != NULL) {
		proc->memblocks = mb->next;

		group_block_release(proc->group, mb->block);
		memblock_free(mb);
	}
}

void proc_group_leave(proc_t* proc) {
	swapgroup_t* group;
	proc_t*	     last;

	sched_preempt_disable();

	group = proc->group;
	if(group == NULL) {
		sched_preempt_enable();
		return;
	}

	proc_group_free_chunks(proc);

	if(proc->image_mb != NULL) {
		group_block_release(group, proc->image_mb->block);
		memblock_free(proc->image_mb);
		proc->image_mb = NULL;
	}

	if(group->resident == proc) group->resident = NULL;

	proc->group	 = NULL;
	proc->image	 = NULL;
	proc->image_size = 0;

	if(--group->members == 0) {
		free(group);
		sched_preempt_enable();
		return;
	}
	if(group->members != 1) {
		sched_preempt_enable();
		return;
	}

	for(last = proc_list; last != NULL; last = last->next) {
		if(last->group == group) break;
	}
	if(last == NULL) {
		sched_preempt_enable();
		return;
	}

	proc_swap_to(last);

	while(last->memblocks != NULL) {
		memblock_t* mb	  = last->memblocks;
		hchunk_t*   chunk = (hchunk_t*)mb->block->home;
		hchunk_t*   scan;

		last->memblocks = mb->next;
		for(scan = last->hchunks; scan != NULL; scan = scan->next) {
			if(scan == chunk) break;
		}
		if(scan == NULL) {
			chunk->base   = mb->block->home;
			chunk->size   = mb->block->size;
			chunk->next   = last->hchunks;
			last->hchunks = chunk;
		}
		group_block_drop(group, mb->block);
		memblock_free(mb);
	}
	if(last->image_mb != NULL) {
		group_block_drop(group, last->image_mb->block);
		memblock_free(last->image_mb);
		last->image_mb = NULL;
	}
	last->group = NULL;

	free(group);
	sched_preempt_enable();
}

int proc_swap_to(proc_t* proc) {
	swapgroup_t* group;
	proc_t*	     resident;
	memblock_t*  mb;

	group = proc->group;

	if(group == NULL) return 0;
	if(group->resident == proc) return 0;

	resident = group->resident;

	if(resident != NULL) {
		if(resident->image_mb != NULL && resident->image_mb->arena == NULL) {
			resident->image_mb->arena = malloc(resident->image_mb->block->size);
			if(resident->image_mb->arena == NULL) return -1;
		}

		for(mb = resident->memblocks; mb != NULL; mb = mb->next) {
			if(mb->arena == NULL) mb->arena = malloc(mb->block->size);
			if(mb->arena == NULL) return -1;
		}

		if(resident->image_mb != NULL) memcpy(resident->image_mb->arena, resident->image_mb->block->home, resident->image_mb->block->size);

		for(mb = resident->memblocks; mb != NULL; mb = mb->next) memcpy(mb->arena, mb->block->home, mb->block->size);
	}

	if(proc->image_mb != NULL && proc->image_mb->arena != NULL) {
		memcpy(proc->image_mb->block->home, proc->image_mb->arena, proc->image_mb->block->size);
		free(proc->image_mb->arena);
		proc->image_mb->arena = NULL;
	}

	for(mb = proc->memblocks; mb != NULL; mb = mb->next) {
		if(mb->arena == NULL) continue;
		memcpy(mb->block->home, mb->arena, mb->block->size);
		free(mb->arena);
		mb->arena = NULL;
	}

	group->resident = proc;
	return 0;
}

void proc_hchunk_free_all(proc_t* proc) {
	hchunk_t* chunk;

	if(proc->group != NULL) {
		proc_group_free_chunks(proc);
		proc->hchunks = NULL;
		return;
	}

	while((chunk = proc->hchunks) != NULL) {
		proc->hchunks = chunk->next;
		/* drop user PTEs before the heap memory is reused */
		if(proc->pmap != pmap_kernel()) pmap_unmap_user(proc->pmap, chunk->base, chunk->size);
		free(chunk->base);
	}
}

void* proc_hchunk_alloc(proc_t* proc, size_t size) {
	hchunk_t* chunk;
	char*	  base;
	size_t	  granted;

	if(proc == NULL || size == 0) return NULL;

	granted = (size + HALLOC_UNIT - 1) & ~(size_t)(HALLOC_UNIT - 1);

	base = malloc(sizeof(hchunk_t) + granted);
	if(base == NULL) return NULL;

	memset(base + sizeof(hchunk_t), 0, granted);

	chunk	      = (hchunk_t*)base;
	chunk->next   = proc->hchunks;
	chunk->base   = base;
	chunk->size   = sizeof(hchunk_t) + granted;
	proc->hchunks = chunk;

	if(proc->pmap != pmap_kernel() && pmap_map_user(proc->pmap, base, chunk->size) != 0) {
		proc->hchunks = chunk->next;
		free(base);
		return NULL;
	}

	if(proc->group != NULL && proc_group_add_chunk(proc, chunk) != 0) {
		if(proc->pmap != pmap_kernel()) pmap_unmap_user(proc->pmap, base, chunk->size);

		proc->hchunks = chunk->next;
		free(base);
		return NULL;
	}

	return base + sizeof(hchunk_t);
}

int sys_halloc(int size) {
	void* base;

	if(size <= 0) return -EINVAL;

	base = proc_hchunk_alloc(proc_current(), (size_t)size);

	return base != NULL ? (int)(paddr_t)base : -ENOMEM;
}

int sys_hfree(void* ptr) {
	proc_t*	     proc = proc_current();
	hchunk_t*    chunk;
	hchunk_t**   clink;
	memblock_t** mlink;

	if(proc == NULL || ptr == NULL) return -EINVAL;

	chunk = (hchunk_t*)((char*)ptr - sizeof(hchunk_t));

	if(proc->group != NULL) {
		for(mlink = &proc->memblocks; *mlink != NULL; mlink = &(*mlink)->next) {
			memblock_t* mb = *mlink;

			if(mb->block->home != chunk) continue;

			*mlink = mb->next;

			for(clink = &proc->hchunks; *clink != NULL; clink = &(*clink)->next) {
				if(*clink == chunk) {
					*clink = chunk->next;
					break;
				}
			}

			if(proc->pmap != pmap_kernel()) pmap_unmap_user(proc->pmap, chunk->base, chunk->size);

			group_block_release(proc->group, mb->block);
			memblock_free(mb);

			return 0;
		}

		return -EINVAL;
	}

	for(clink = &proc->hchunks; *clink != NULL; clink = &(*clink)->next) {
		if(*clink == chunk) {
			*clink = chunk->next;

			if(proc->pmap != pmap_kernel()) pmap_unmap_user(proc->pmap, chunk->base, chunk->size);

			free(chunk->base);
			return 0;
		}
	}

	return -EINVAL;
}

void proc_vfork_done(proc_t* proc) {
	intr_flags_t flags;

	if(!proc->vfork) return;

	sched_preempt_disable();

	flags	    = spinlock_lock_irqsave(&proc_lock);
	proc->vfork = 0;
	if(proc->parent != NULL) {
		_vfork_restore(&proc->vfork_ctx, &proc->vfork_thread_ctx);
		proc->parent->thread->context = proc->vfork_thread_ctx;
	}
	spinlock_unlock_irqrestore(&proc_lock, flags);

	waiter_wakeup(&proc->vforkwait);
}

#ifdef __m68k__
int sys_fork(struct iregs* iregs);

int sys_vfork(struct iregs* iregs) {
	/* Dynamic binaries need their own stack; use fork semantics. */
	return sys_fork(iregs);
}
#else
int sys_vfork(struct iregs* iregs) {
	proc_t*	     parent = proc_current();
	proc_t*	     child;
	thread_t*    cthread;
	intr_flags_t flags;

	if(parent == NULL) return -ESRCH;

	child = proc_alloc();
	if(child == NULL) return -ENOMEM;

	cthread = malloc(sizeof(*cthread));
	if(cthread == NULL) {
		free(child);
		return -ENOMEM;
	}
	memset(cthread, 0, sizeof(*cthread));

	if(_thread_fpu_inherit(cthread, thread_current()) != 0) {
		free(cthread);
		free(child);
		return -ENOMEM;
	}

	cthread->state	    = THREAD_WAITING;
	cthread->stack_base = parent->thread->stack_base;
	cthread->stack_size = parent->thread->stack_size;
	cthread->quantum    = SCHED_QUANTUM;
	cthread->proc	    = child;
	cthread->tls_base   = thread_current()->tls_base;

	cthread->kstack_base = malloc(KSTACK_SIZE);
	if(cthread->kstack_base == NULL) {
		free(cthread);
		free(child);
		return -ENOMEM;
	}
	cthread->kstack_size = KSTACK_SIZE;

	_vfork_context(&cthread->context, iregs, 0);
#ifdef __m68k__
	cthread->context.sp = ((unsigned int)cthread->kstack_base + cthread->kstack_size) & ~3U;
#endif

	child->parent = parent;
	child->thread = cthread;
	child->vfork  = 1;

	file_fork_proc(parent, child);
	strcpy(child->cwd, parent->cwd);
	strcpy(child->root, parent->root);
	memcpy(child->sighand, parent->sighand, sizeof(child->sighand));
	memcpy(child->sighand_mask, parent->sighand_mask, sizeof(child->sighand_mask));
	memcpy(child->sighand_flags, parent->sighand_flags, sizeof(child->sighand_flags));
	child->sig_mask	    = parent->sig_mask;
	child->sigsusp	    = parent->sigsusp;
	child->sigsusp_mask = parent->sigsusp_mask;

	child->ruid    = parent->ruid;
	child->euid    = parent->euid;
	child->suid    = parent->suid;
	child->rgid    = parent->rgid;
	child->egid    = parent->egid;
	child->sgid    = parent->sgid;
	child->ngroups = parent->ngroups;
	memcpy(child->groups, parent->groups, sizeof(child->groups));

	child->pgid	     = parent->pgid;
	child->sid	     = parent->sid;
	child->nice	     = parent->nice;
	child->ctty	     = parent->ctty;
	child->ctty_acquired = parent->ctty_acquired;
	strcpy(child->login_name, parent->login_name);
	memcpy(child->rlimit, parent->rlimit, sizeof(child->rlimit));

	child->pmap = parent->pmap;
	pmap_ref(child->pmap);

	proc_insert(child);

	_vfork_context(&child->vfork_thread_ctx, iregs, child->pid);
	_vfork_save(&child->vfork_ctx, iregs);

	flags = spinlock_lock_irqsave(&proc_lock);

	sched_add(cthread);

	while(child->vfork) waiter_sleep(&child->vforkwait, &proc_lock, flags);
	spinlock_unlock_irqrestore(&proc_lock, flags);

	return child->pid;
}
#endif

int sys_fork(struct iregs* iregs) {
	proc_t*	     parent = proc_current();
	proc_t*	     child;
	thread_t*    cthread;
	swapgroup_t* group;
	memblock_t*  mb;
	memblock_t** mblink;
	hchunk_t*    chunk;
	swapblock_t* block;
	int	     forming;

	if(parent == NULL) return -ESRCH;
	if(parent->image == NULL) return -ENOSYS;

	child = proc_alloc();
	if(child == NULL) return -ENOMEM;

	cthread = malloc(sizeof(*cthread));
	if(cthread == NULL) {
		free(child);
		return -ENOMEM;
	}
	memset(cthread, 0, sizeof(*cthread));

	if(_thread_fpu_inherit(cthread, thread_current()) != 0) {
		free(cthread);
		free(child);
		return -ENOMEM;
	}

	sched_preempt_disable();

	forming = parent->group == NULL;

	if(forming) {
		group = malloc(sizeof(*group));
		if(group == NULL) goto fail;
		memset(group, 0, sizeof(*group));

		group->members	= 1;
		group->resident = parent;
		parent->group	= group;

		block = group_block_new(group, parent->image, parent->image_size, 1);
		if(block == NULL) goto fail_form;
		parent->image_mb = memblock_new(block);
		if(parent->image_mb == NULL) goto fail_form;

		for(chunk = parent->hchunks; chunk != NULL; chunk = chunk->next) {
			block = group_block_new(group, chunk->base, chunk->size, 1);
			if(block == NULL) goto fail_form;

			mb = memblock_new(block);
			if(mb == NULL) goto fail_form;

			mb->next	  = parent->memblocks;
			parent->memblocks = mb;
		}
	} else {
		group = parent->group;
	}

	child->group	  = group;
	child->image	  = parent->image;
	child->image_size = parent->image_size;

	block		= parent->image_mb->block;
	child->image_mb = memblock_new(block);
	if(child->image_mb == NULL) goto fail_child;
	child->image_mb->arena = malloc(block->size);
	if(child->image_mb->arena == NULL) goto fail_child;
	block->refs++;
	memcpy(child->image_mb->arena, block->home, block->size);

	mblink = &child->memblocks;
	for(mb = parent->memblocks; mb != NULL; mb = mb->next) {
		memblock_t* nmb = memblock_new(mb->block);

		if(nmb == NULL) goto fail_child;

		nmb->arena = malloc(mb->block->size);
		if(nmb->arena == NULL) {
			memblock_free(nmb);
			goto fail_child;
		}

		mb->block->refs++;
		memcpy(nmb->arena, mb->block->home, mb->block->size);

		*mblink = nmb;
		mblink	= &nmb->next;
	}

	child->pmap = pmap_create();
	if(child->pmap == NULL) goto fail_child;

	if(pmap_map_user(child->pmap, child->image, child->image_size) != 0) goto fail_child;

	for(mb = child->memblocks; mb != NULL; mb = mb->next) {
		if(pmap_map_user(child->pmap, mb->block->home, mb->block->size) != 0) goto fail_child;
	}

	cthread->state	    = THREAD_WAITING;
	cthread->stack_base = parent->thread->stack_base;
	cthread->stack_size = parent->thread->stack_size;
	cthread->quantum    = SCHED_QUANTUM;
	cthread->proc	    = child;
	cthread->tls_base   = thread_current()->tls_base;

	_vfork_context(&cthread->context, iregs, 0);

	if(parent->thread->kstack_base != NULL && parent->thread->kstack_size != 0) {
		cthread->kstack_base = malloc(parent->thread->kstack_size);
		if(cthread->kstack_base == NULL) goto fail_child;
		cthread->kstack_size = parent->thread->kstack_size;
	}
#ifdef __m68k__
	if(cthread->kstack_base != NULL)
		cthread->context.sp = ((unsigned int)cthread->kstack_base + cthread->kstack_size) & ~3U;
#endif

	/* past the last failure path: count the child only here */
	group->members++;

	child->parent	= parent;
	child->thread	= cthread;
	child->umask	= parent->umask;
	child->brk	= parent->brk;
	child->brk_base = parent->brk_base;
	child->brk_max	= parent->brk_max;
	child->hchunks	= NULL;

	file_fork_proc(parent, child);
	strcpy(child->cwd, parent->cwd);
	strcpy(child->root, parent->root);
	memcpy(child->sighand, parent->sighand, sizeof(child->sighand));
	memcpy(child->sighand_mask, parent->sighand_mask, sizeof(child->sighand_mask));
	memcpy(child->sighand_flags, parent->sighand_flags, sizeof(child->sighand_flags));
	child->sig_mask	    = parent->sig_mask;
	child->sigsusp	    = parent->sigsusp;
	child->sigsusp_mask = parent->sigsusp_mask;

	child->ruid    = parent->ruid;
	child->euid    = parent->euid;
	child->suid    = parent->suid;
	child->rgid    = parent->rgid;
	child->egid    = parent->egid;
	child->sgid    = parent->sgid;
	child->ngroups = parent->ngroups;
	memcpy(child->groups, parent->groups, sizeof(child->groups));

	child->pgid	     = parent->pgid;
	child->sid	     = parent->sid;
	child->nice	     = parent->nice;
	child->ctty	     = parent->ctty;
	child->ctty_acquired = parent->ctty_acquired;
	strcpy(child->login_name, parent->login_name);
	memcpy(child->rlimit, parent->rlimit, sizeof(child->rlimit));

	proc_insert(child);

	sched_add(cthread);

	sched_preempt_enable();

	return child->pid;

fail_child:
	if(child->pmap != NULL && child->pmap != pmap_kernel()) {
		pmap_destroy(child->pmap);
		child->pmap = pmap_kernel();
	}
	if(cthread->kstack_base != NULL) free(cthread->kstack_base);
	while((mb = child->memblocks) != NULL) {
		child->memblocks = mb->next;
		mb->block->refs--;
		memblock_free(mb);
	}
	if(child->image_mb != NULL) {
		child->image_mb->block->refs--;
		memblock_free(child->image_mb);
		child->image_mb = NULL;
	}
	child->group = NULL;

	if(!forming) goto fail;

fail_form:
	while((mb = parent->memblocks) != NULL) {
		parent->memblocks = mb->next;
		group_block_drop(group, mb->block);
		memblock_free(mb);
	}
	if(parent->image_mb != NULL) {
		group_block_drop(group, parent->image_mb->block);
		memblock_free(parent->image_mb);
		parent->image_mb = NULL;
	}
	while(group->blocks != NULL) group_block_drop(group, group->blocks);
	parent->group = NULL;
	free(group);

fail:
	free(cthread);
	free(child);
	sched_preempt_enable();
	return -ENOMEM;
}

int sys_getpid(void) {
	proc_t* proc;

	if((proc = proc_current()) != NULL) return proc->pid;

	return 0;
}

int sys_getuid(void) {
	proc_t* proc = proc_current();

	return proc != NULL ? proc->ruid : 0;
}

int sys_geteuid(void) {
	proc_t* proc = proc_current();

	return proc != NULL ? proc->euid : 0;
}

int sys_getgid(void) {
	proc_t* proc = proc_current();

	return proc != NULL ? proc->rgid : 0;
}

int sys_getegid(void) {
	proc_t* proc = proc_current();

	return proc != NULL ? proc->egid : 0;
}

int sys_getppid(void) {
	proc_t* proc = proc_current();

	if(proc == NULL || proc->parent == NULL) return 1;

	return proc->parent->pid;
}

int sys_setuid(uid_t uid) {
	proc_t* proc = proc_current();

	if(proc == NULL) return -ESRCH;

	if(proc->euid == 0) {
		proc->ruid = uid;
		proc->euid = uid;
		proc->suid = uid;
	} else if(uid == proc->ruid || uid == proc->suid) {
		proc->euid = uid;
	} else {
		return -EPERM;
	}

	return 0;
}

int sys_setgid(gid_t gid) {
	proc_t* proc = proc_current();

	if(proc == NULL) return -ESRCH;

	if(proc->egid == 0) {
		proc->rgid = gid;
		proc->egid = gid;
		proc->sgid = gid;
	} else if(gid == proc->rgid || gid == proc->sgid) {
		proc->egid = gid;
	} else {
		return -EPERM;
	}

	return 0;
}

int sys_seteuid(uid_t uid) {
	proc_t* proc = proc_current();

	if(proc == NULL) return -ESRCH;

	if(proc->euid == 0) {
		proc->euid = uid;
	} else if(uid == proc->ruid || uid == proc->euid || uid == proc->suid) {
		proc->euid = uid;
	} else {
		return -EPERM;
	}

	return 0;
}

int sys_setegid(gid_t gid) {
	proc_t* proc = proc_current();

	if(proc == NULL) return -ESRCH;

	if(proc->egid == 0) {
		proc->egid = gid;
	} else if(gid == proc->rgid || gid == proc->egid || gid == proc->sgid) {
		proc->egid = gid;
	} else {
		return -EPERM;
	}

	return 0;
}

int sys_getgroups(int size, gid_t* list) {
	proc_t* proc;
	int	error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(size == 0) return proc->ngroups;
	if(list == NULL) return -EINVAL;
	if(size < proc->ngroups) return -EINVAL;

	if(proc->ngroups > 0) {
		error = copyout(list, proc->groups, sizeof(gid_t) * (size_t)proc->ngroups);
		if(error) return error;
	}

	return proc->ngroups;
}

int sys_setgroups(int size, const gid_t* list) {
	proc_t* proc;
	gid_t	kgroups[NGROUPS_MAX];
	int	error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(proc->euid != 0) return -EPERM;
	if(size < 0 || size > NGROUPS_MAX) return -EINVAL;

	if(size > 0) {
		if(list == NULL) return -EINVAL;

		error = copyin(kgroups, list, sizeof(gid_t) * (size_t)size);
		if(error) return error;

		memcpy(proc->groups, kgroups, sizeof(gid_t) * (size_t)size);
	}

	proc->ngroups = size;

	return 0;
}

int sys_signal(int sig, sig_t handler) {
	proc_t* proc;
	sig_t	old;

	if(sig <= 0 || sig >= NSIG) return -EINVAL;
	if(sig == SIGKILL || sig == SIGSTOP) return -EINVAL;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	old			 = proc->sighand[sig];
	proc->sighand[sig]	 = handler;
	proc->sighand_mask[sig]	 = 0;
	proc->sighand_flags[sig] = 0;

	return (int)old;
}

#define SIG_UNBLOCKABLE ((1U << SIGKILL) | (1U << SIGSTOP))

int sys_sigaction(int sig, const struct sigaction* act, struct sigaction* oact) {
	proc_t*		 proc;
	struct sigaction kact;
	struct sigaction koact;
	int		 error;

	if(sig <= 0 || sig >= NSIG) return -EINVAL;
	if(act != NULL && (sig == SIGKILL || sig == SIGSTOP)) return -EINVAL;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(oact != NULL) {
		koact.sa_handler = proc->sighand[sig];
		koact.sa_mask	 = proc->sighand_mask[sig];
		koact.sa_flags	 = proc->sighand_flags[sig];

		error = copyout(oact, &koact, sizeof(koact));
		if(error) return error;
	}

	if(act != NULL) {
		error = copyin(&kact, act, sizeof(kact));
		if(error) return error;

		proc->sighand[sig]	 = kact.sa_handler;
		proc->sighand_mask[sig]	 = kact.sa_mask & ~SIG_UNBLOCKABLE;
		proc->sighand_flags[sig] = kact.sa_flags;
	}

	return 0;
}

int sys_sigprocmask(int how, const sigset_t* set, sigset_t* oset) {
	proc_t*	 proc;
	sigset_t kset;
	int	 error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	if(set != NULL && how != SIG_BLOCK && how != SIG_UNBLOCK && how != SIG_SETMASK) return -EINVAL;

	if(oset != NULL) {
		error = copyout(oset, &proc->sig_mask, sizeof(proc->sig_mask));
		if(error) return error;
	}

	if(set == NULL) return 0;

	error = copyin(&kset, set, sizeof(kset));
	if(error) return error;

	kset &= ~SIG_UNBLOCKABLE;

	switch(how) {
	case SIG_BLOCK:
		proc->sig_mask |= kset;
		break;
	case SIG_UNBLOCK:
		proc->sig_mask &= ~kset;
		break;
	case SIG_SETMASK:
		proc->sig_mask = kset;
		break;
	}

	return 0;
}

int sys_sigpending(sigset_t* set) {
	proc_t*	 proc;
	sigset_t pending;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;
	if(set == NULL) return -EINVAL;

	pending = proc->sig_pending & proc->sig_mask;

	return copyout(set, &pending, sizeof(pending));
}

int sys_sigsuspend(const sigset_t* set) {
	proc_t*	     proc;
	sigset_t     kset;
	sigset_t     old;
	intr_flags_t flags;
	int	     error;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;
	if(set == NULL) return -EINVAL;

	error = copyin(&kset, set, sizeof(kset));
	if(error) return error;

	kset &= ~SIG_UNBLOCKABLE;

	flags = spinlock_lock_irqsave(&proc_lock);

	old	       = proc->sig_mask;
	proc->sig_mask = kset;

	while(!signal_pending_eintr(proc)) waiter_sleep(&proc->sigwait, &proc_lock, flags);

	proc->sigsusp_mask = old;
	proc->sigsusp	   = 1;

	spinlock_unlock_irqrestore(&proc_lock, flags);

	return -EINTR;
}

int sys_sleep(unsigned int seconds) {
	proc_t*	      proc = proc_current();
	unsigned long deadline;
	unsigned long now;

	if(proc == NULL) return -ESRCH;
	if(seconds == 0 || hz == 0) return 0;

	deadline = ticks + (unsigned long)seconds * (unsigned long)hz;

	for(;;) {
		if(signal_pending_eintr(proc)) break;

		now = ticks;

		if((long)(now - deadline) >= 0) return 0;

		sched_sleep_until(deadline);
	}

	now = ticks;

	if((long)(now - deadline) >= 0) return 0;

	return (int)((deadline - now + (unsigned long)hz - 1) / (unsigned long)hz);
}

int sys_alarm(unsigned int seconds) {
	proc_t*	      self = proc_current();
	intr_flags_t  flags;
	unsigned long now;
	unsigned long remain;

	if(self == NULL) return -ESRCH;
	if(hz == 0) return 0;

	flags = spinlock_lock_irqsave(&proc_lock);

	now    = ticks;
	remain = 0;

	if(self->alarm_armed && (long)(self->alarm_deadline - now) > 0) remain = (self->alarm_deadline - now + (unsigned long)hz - 1) / (unsigned long)hz;

	if(seconds == 0) {
		self->alarm_armed = 0;
	} else {
		self->alarm_deadline = now + (unsigned long)seconds * (unsigned long)hz;
		self->alarm_armed    = 1;
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	return (int)remain;
}

void proc_alarm_check(void) {
	proc_t*	     fired[16];
	proc_t*	     proc;
	intr_flags_t flags;
	int	     nfired;
	int	     i;

	flags = spinlock_lock_irqsave(&proc_lock);

	nfired = 0;
	for(proc = proc_list; proc != NULL; proc = proc->next) {
		if(!proc->alarm_armed) continue;
		if((long)(ticks - proc->alarm_deadline) < 0) continue;

		proc->alarm_armed = 0;

		signal_post_locked(proc, SIGALRM);

		if(nfired < 16) fired[nfired++] = proc;
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	for(i = 0; i < nfired; i++) {
		waiter_wakeup(&fired[i]->sigwait);

		/* mirror sys_kill: a posted signal must also reach threads blocked outside sigwait (e.g. in select) */
		if(fired[i]->thread != NULL) sched_wakeup(fired[i]->thread);
	}
}

#define SIG_STOP_MASK ((1U << SIGSTOP) | (1U << SIGTSTP) | (1U << SIGTTIN) | (1U << SIGTTOU))

static int signal_is_stop_default(int sig) {
	switch(sig) {
	case SIGSTOP:
	case SIGTSTP:
	case SIGTTIN:
	case SIGTTOU:
		return 1;
	default:
		return 0;
	}
}

static void signal_post_locked(proc_t* proc, int sig) {
	if(sig == SIGCONT) {
		proc->sig_pending &= ~SIG_STOP_MASK;

		if(proc->state == PROC_STOPPED) proc->state = PROC_ALIVE;
	} else if(signal_is_stop_default(sig)) {
		proc->sig_pending &= ~(1U << SIGCONT);
	}

	proc->sig_pending |= (1U << sig);
}

static int kill_match(proc_t* self, proc_t* target, pid_t pid) {
	if(pid > 0) return target->pid == pid;
	if(pid == 0) return self != NULL && target->pgid == self->pgid;
	if(pid == -1) return target != self && target->pid != 1;

	return target->pgid == -pid;
}

int sys_kill(pid_t pid, int sig) {
	proc_t*	     self = proc_current();
	proc_t*	     target;
	intr_flags_t flags;
	int	     found;

	if(sig < 0 || sig >= NSIG) return -EINVAL;

	flags = spinlock_lock_irqsave(&proc_lock);

	found = 0;
	for(target = proc_list; target != NULL; target = target->next) {
		if(!kill_match(self, target, pid)) continue;

		found = 1;

		if(sig != 0) {
			signal_post_locked(target, sig);
			if(target->thread != NULL) {
				waiter_wakeup(&target->sigwait);
				waiter_wakeup(&target->stopwait);
				sched_wakeup(target->thread);
			}
		}
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(!found) return -ESRCH;

	return 0;
}

int sys_setpgid(pid_t pid, pid_t pgid) {
	proc_t*	     self = proc_current();
	proc_t*	     target;
	intr_flags_t flags;
	int	     found;

	if(self == NULL) return -ESRCH;
	if(pgid < 0) return -EINVAL;
	if(pid == 0) pid = self->pid;
	if(pgid == 0) pgid = pid;

	flags = spinlock_lock_irqsave(&proc_lock);

	found = 0;
	for(target = proc_list; target != NULL; target = target->next) {
		if(target->pid == pid) {
			found = 1;
			break;
		}
	}

	if(!found) {
		spinlock_unlock_irqrestore(&proc_lock, flags);
		return -ESRCH;
	}

	if(target != self && (target->parent != self || target->pgid != self->pgid)) {
		spinlock_unlock_irqrestore(&proc_lock, flags);
		return -EPERM;
	}

	target->pgid = pgid;

	spinlock_unlock_irqrestore(&proc_lock, flags);

	return 0;
}

int sys_getpgid(pid_t pid) {
	proc_t*	     self = proc_current();
	proc_t*	     target;
	intr_flags_t flags;
	pid_t	     pgid;

	if(self == NULL) return -ESRCH;
	if(pid == 0) return self->pgid;

	flags = spinlock_lock_irqsave(&proc_lock);

	pgid = -1;
	for(target = proc_list; target != NULL; target = target->next) {
		if(target->pid == pid) {
			pgid = target->pgid;
			break;
		}
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(pgid < 0) return -ESRCH;

	return pgid;
}

int sys_setsid(void) {
	proc_t*	     self = proc_current();
	intr_flags_t flags;
	pid_t	     sid;

	if(self == NULL) return -ESRCH;

	flags = spinlock_lock_irqsave(&proc_lock);

	if(self->pgid == self->pid) {
		spinlock_unlock_irqrestore(&proc_lock, flags);
		return -EPERM;
	}

	self->sid  = self->pid;
	self->pgid = self->pid;

	/* a new session starts with no controlling terminal and no login name */
	self->ctty	    = DEVICE_ERROR;
	self->ctty_acquired = 0;
	self->login_name[0] = '\0';

	sid = self->pid;

	spinlock_unlock_irqrestore(&proc_lock, flags);

	return sid;
}

int sys_getrlimit(int resource, struct rlimit* rlp) {
	proc_t* proc = proc_current();
	int	error;

	if(proc == NULL) return -ESRCH;
	if(resource < 0 || resource >= RLIM_NLIMITS) return -EINVAL;
	if(rlp == NULL) return -EFAULT;

	error = copyout(rlp, &proc->rlimit[resource], sizeof(*rlp));
	if(error) return -error;

	return 0;
}

int sys_getrusage(int who, struct rusage* rusage) {
	proc_t*	      proc = proc_current();
	struct rusage ru;
	unsigned long total;
	int	      error;

	if(proc == NULL) return -ESRCH;
	if(rusage == NULL) return -EFAULT;

	switch(who) {
	case RUSAGE_SELF:
		total = sched_proc_ticks(proc);
		break;
	case RUSAGE_CHILDREN:
		total = proc->child_ticks;
		break;
	default:
		return -EINVAL;
	}

	rusage_fill(&ru, total);

	error = copyout(rusage, &ru, sizeof(ru));
	if(error) return -error;

	return 0;
}

int sys_setrlimit(int resource, const struct rlimit* rlp) {
	proc_t*	      proc = proc_current();
	struct rlimit lim;
	int	      error;

	if(proc == NULL) return -ESRCH;
	if(resource < 0 || resource >= RLIM_NLIMITS) return -EINVAL;
	if(rlp == NULL) return -EFAULT;

	error = copyin(&lim, rlp, sizeof(lim));
	if(error) return -error;

	if(lim.rlim_cur < 0 || lim.rlim_max < 0) return -EINVAL;
	if(lim.rlim_cur > lim.rlim_max) return -EINVAL;

	if(lim.rlim_max > proc->rlimit[resource].rlim_max && proc->euid != 0) return -EPERM;

	proc->rlimit[resource] = lim;

	return 0;
}

static int priority_match(proc_t* self, proc_t* target, int which, id_t who) {
	switch(which) {
	case PRIO_PROCESS:
		return target->pid == (who == 0 ? self->pid : who);
	case PRIO_PGRP:
		return target->pgid == (who == 0 ? self->pgid : who);
	case PRIO_USER:
		return target->ruid == (who == 0 ? self->ruid : who);
	}

	return 0;
}

int sys_getpriority(int which, id_t who) {
	proc_t*	     self = proc_current();
	proc_t*	     target;
	intr_flags_t flags;
	int	     best;
	int	     found;

	if(self == NULL) return -ESRCH;
	if(which < 0 || which > PRIO_USER) return -EINVAL;
	if(who < 0) return -EINVAL;

	flags = spinlock_lock_irqsave(&proc_lock);

	best  = PRIO_MAX + 1;
	found = 0;
	for(target = proc_list; target != NULL; target = target->next) {
		if(!priority_match(self, target, which, who)) continue;

		found = 1;
		if(target->nice < best) best = target->nice;
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(!found) return -ESRCH;

	/* add 20 so it does not collide with error */
	return best + 20;
}

int sys_setpriority(int which, id_t who, int prio) {
	proc_t*	     self = proc_current();
	proc_t*	     target;
	intr_flags_t flags;
	int	     error;

	if(self == NULL) return -ESRCH;
	if(which < 0 || which > PRIO_USER) return -EINVAL;
	if(who < 0) return -EINVAL;
	if(prio < PRIO_MIN || prio > PRIO_MAX) return -EINVAL;

	flags = spinlock_lock_irqsave(&proc_lock);

	error = -ESRCH;
	for(target = proc_list; target != NULL; target = target->next) {
		if(!priority_match(self, target, which, who)) continue;

		if(error == -ESRCH) error = 0;

		if(self->euid != 0 && self->euid != target->ruid && self->euid != target->euid) {
			error = -EPERM;
			break;
		}

		if(prio < target->nice && self->euid != 0) {
			error = -EACCES;
			break;
		}
	}

	if(error == 0) {
		for(target = proc_list; target != NULL; target = target->next) {
			if(priority_match(self, target, which, who)) target->nice = prio;
		}
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	return error;
}

int sys_setlogin(const char* name) {
	proc_t*	     self = proc_current();
	char	     buf[MAXLOGNAME];
	intr_flags_t flags;
	int	     error;

	if(self == NULL) return -ESRCH;
	if(self->euid != 0) return -EPERM;
	if(name == NULL) return -EFAULT;

	error = copyinstr(buf, name, sizeof(buf), NULL);
	if(error != 0) {
		/* BSD */
		if(error == ENAMETOOLONG) return -EINVAL;

		return -error;
	}

	flags = spinlock_lock_irqsave(&proc_lock);

	strcpy(self->login_name, buf);

	spinlock_unlock_irqrestore(&proc_lock, flags);

	return 0;
}

int sys_getlogin(char* buf, size_t size) {
	proc_t*	     self = proc_current();
	char	     name[MAXLOGNAME];
	intr_flags_t flags;
	int	     error;

	if(self == NULL) return -ESRCH;
	if(buf == NULL) return -EFAULT;

	flags = spinlock_lock_irqsave(&proc_lock);

	strcpy(name, self->login_name);

	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(strlen(name) + 1 > size) return -ERANGE;

	error = copyout(buf, name, strlen(name) + 1);
	if(error != 0) return -error;

	return 0;
}

int proc_ctty_held(dev_t dev, proc_t* self) {
	proc_t*	     target;
	intr_flags_t flags;
	int	     held;

	flags = spinlock_lock_irqsave(&proc_lock);

	held = 0;
	for(target = proc_list; target != NULL; target = target->next) {
		if(target == self) continue;
		if(target->ctty != dev) continue;
		if(!target->ctty_acquired) continue;
		if(target->sid == self->sid) continue;

		held = 1;
		break;
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	return held;
}

void proc_post_signal(proc_t* proc, int sig) {
	intr_flags_t flags;
	int	     stopped;

	if(proc == NULL || sig <= 0 || sig >= NSIG) return;

	flags = spinlock_lock_irqsave(&proc_lock);

	stopped = proc->state == PROC_STOPPED;
	signal_post_locked(proc, sig);

	waiter_wakeup(&proc->sigwait);
	if(stopped) waiter_wakeup(&proc->stopwait);

	spinlock_unlock_irqrestore(&proc_lock, flags);
}

void proc_post_signal_group(pid_t pgid, int sig) {
	proc_t*	     target;
	intr_flags_t flags;

	if(sig <= 0 || sig >= NSIG) return;

	flags = spinlock_lock_irqsave(&proc_lock);

	for(target = proc_list; target != NULL; target = target->next) {
		if(target->pgid != pgid) continue;

		signal_post_locked(target, sig);
		if(target->thread != NULL) {
			waiter_wakeup(&target->sigwait);
			waiter_wakeup(&target->stopwait);
			sched_wakeup(target->thread);
		}
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);
}

static void proc_exit_signal(int sig) {
	proc_t* proc;

	proc = proc_current();

	if(proc != NULL) proc->sigdeath = sig;

	proc_exit(0);
}

static void proc_stop(int sig) {
	proc_t*	     proc = proc_current();
	proc_t*	     parent;
	intr_flags_t flags;
	int	     kill;

	if(proc == NULL) return;

	flags = spinlock_lock_irqsave(&proc_lock);

	proc->state	    = PROC_STOPPED;
	proc->stopsig	    = sig;
	proc->stop_reported = 0;
	parent		    = proc->parent;

	if(parent != NULL) {
		waiter_wakeup(&parent->childwait);
		signal_post_locked(parent, SIGCHLD);
		waiter_wakeup(&parent->sigwait);
		if(parent->thread != NULL) sched_wakeup(parent->thread);
	}

	while(proc->state == PROC_STOPPED && !(proc->sig_pending & (1U << SIGKILL))) waiter_sleep(&proc->stopwait, &proc_lock, flags);

	kill = (proc->sig_pending & (1U << SIGKILL)) != 0;

	if(kill) proc->sig_pending &= ~(1U << SIGKILL);

	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(kill) proc_exit_signal(SIGKILL);
}

static int signal_is_fatal_default(int sig) {
	switch(sig) {
	case SIGCHLD:
	case SIGURG:
	case SIGWINCH:
	case SIGCONT:
	case SIGSTOP:
	case SIGTSTP:
	case SIGTTIN:
	case SIGTTOU:
		return 0;
	default:
		return 1;
	}
}

static int signal_actionable(proc_t* proc, int sig) {
	sig_t handler;

	if(sig == SIGKILL) return 1;

	handler = proc->sighand[sig];

	if(handler == SIG_IGN) return 0;

	if(handler == SIG_DFL) return signal_is_fatal_default(sig) || signal_is_stop_default(sig);

	return 1;
}

int signal_pending_eintr(proc_t* proc) {
	int sig;

	if(proc == NULL || proc->sig_active != 0) return 0;

	for(sig = 1; sig < NSIG; sig++) {
		if(!(proc->sig_pending & (1U << sig))) continue;

		if(sig != SIGKILL && sig != SIGSTOP && (proc->sig_mask & (1U << sig))) continue;

		if(signal_actionable(proc, sig)) return 1;
	}

	return 0;
}

void signal_deliver(struct iregs* iregs) {
	proc_t* proc;
	sig_t	handler;
	int	sig;

	proc = proc_current();

	if(proc == NULL || proc->sig_active != 0) return;

	for(sig = 1; sig < NSIG; sig++) {
		if(!(proc->sig_pending & (1U << sig))) continue;

		if(sig != SIGKILL && sig != SIGSTOP && (proc->sig_mask & (1U << sig))) continue;

		if(sig == SIGKILL) {
			proc->sig_pending &= ~(1U << sig);
			proc_exit_signal(SIGKILL);
		}

		handler = proc->sighand[sig];

		if(handler == SIG_IGN) {
			proc->sig_pending &= ~(1U << sig);
			continue;
		}

		if(handler == SIG_DFL) {
			if(signal_is_stop_default(sig)) {
				proc->sig_pending &= ~(1U << sig);
				proc_stop(sig);
				continue;
			}

			if(!signal_is_fatal_default(sig)) {
				proc->sig_pending &= ~(1U << sig);
				continue;
			}

			proc->sig_pending &= ~(1U << sig);
			proc_exit_signal(sig);
		}

		proc->sig_pending &= ~(1U << sig);

		if(_signal_deliver(iregs, sig, handler) != 0) {
			proc->sig_pending |= (1U << sig);

			if(proc->sigsusp) {
				proc->sig_mask = proc->sigsusp_mask;
				proc->sigsusp  = 0;
			}

			return;
		}

		proc->sigsave_mask = proc->sigsusp ? proc->sigsusp_mask : proc->sig_mask;
		proc->sigsusp	   = 0;
		proc->sig_mask |= proc->sighand_mask[sig];
		if(!(proc->sighand_flags[sig] & SA_NODEFER)) proc->sig_mask |= (1U << sig);

		if(proc->sighand_flags[sig] & SA_RESETHAND) {
			proc->sighand[sig]	 = SIG_DFL;
			proc->sighand_mask[sig]	 = 0;
			proc->sighand_flags[sig] = 0;
		}

		return;
	}

	if(proc->sigsusp) {
		proc->sig_mask = proc->sigsusp_mask;
		proc->sigsusp  = 0;
	}
}

int sys_sigreturn(struct iregs* iregs) {
	proc_t* proc;
	int	active;
	int	r;

	proc   = proc_current();
	active = proc != NULL ? proc->sig_active : 0;

	r = _signal_return(iregs);

	if(proc != NULL && active != 0 && proc->sig_active == 0) proc->sig_mask = proc->sigsave_mask;

	return r;
}

int sys_umask(mode_t mask) {
	proc_t* proc;
	mode_t	old;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	old	    = proc->umask;
	proc->umask = mask & 0777;

	return old;
}
