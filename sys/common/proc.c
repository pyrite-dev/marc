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
#include <sys/swap.h>
#include <sys/vm.h>
#include <sys/mutex.h>
#include <sys/mman.h>
#include <sys/vfs.h>
#include <sys/cdev.h>
#include <sys/major.h>
#include <sys/interrupt.h>

#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define KSTACK_SIZE 8192

#define PROC_STACK_SIZE KSTACK_SIZE

static spinlock_t   proc_lock;
static mutex_t	    swap_lock;
static proc_t*	    proc_list;
static pid_t	    proc_nextpid;
static unsigned int proc_nexttid;

static void    signal_post_locked(proc_t* proc, int sig);
static void    proc_free(proc_t* proc);
static proc_t* swap_deferred;

void proc_swap_ref(proc_t* proc) {
	intr_flags_t flags;

	if(proc == NULL) return;
	flags = spinlock_lock_irqsave(&proc_lock);
	proc->swap_ref++;
	spinlock_unlock_irqrestore(&proc_lock, flags);
}

void proc_swap_unref(proc_t* proc) {
	proc_t*	     dead = NULL;
	proc_t**     link;
	intr_flags_t flags;

	if(proc == NULL) return;
	flags = spinlock_lock_irqsave(&proc_lock);
	if(proc->swap_ref > 0) proc->swap_ref--;
	for(link = &swap_deferred; *link != NULL;) {
		proc_t* deferred = *link;

		if(deferred->swap_ref == 0) {
			*link	       = deferred->next;
			deferred->next = dead;
			dead	       = deferred;
		} else {
			link = &deferred->next;
		}
	}
	spinlock_unlock_irqrestore(&proc_lock, flags);
	while(dead != NULL) {
		proc_t* next = dead->next;

		proc_free(dead);
		dead = next;
	}
}

void proc_init(void) {
	spinlock_init(&proc_lock);
	mutex_init(&swap_lock);

	proc_list    = NULL;
	proc_nextpid = 1;
	proc_nexttid = 1;
}

proc_t* proc_current(void) {
	thread_t* thread = thread_current();

	if(thread == NULL) return NULL;

	return thread->proc;
}

int proc_alive(pid_t pid) {
	proc_t*	     proc;
	intr_flags_t flags;
	int	     alive;

	alive = 0;
	flags = spinlock_lock_irqsave(&proc_lock);
	for(proc = proc_list; proc != NULL; proc = proc->next) {
		if(proc->pid == pid && proc->state != PROC_ZOMBIE) alive = 1;
	}
	spinlock_unlock_irqrestore(&proc_lock, flags);

	return alive;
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
	{
		struct timeval tv;

		microtime(&tv);
		proc->start_time = tv.tv_sec;
	}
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
	thread_t*    thread;
	thread_t*    next;
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&proc_lock);
	if(proc->swap_ref > 0) {
		proc->next    = swap_deferred;
		swap_deferred = proc;
		spinlock_unlock_irqrestore(&proc_lock, flags);
		return;
	}
	spinlock_unlock_irqrestore(&proc_lock, flags);

	{
		int paged_image = vm_image_owned(proc);
		sched_preempt_disable();
		proc_hchunk_free_all(proc);
		if(paged_image) proc->image = NULL;
	}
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

	proc->parent = proc_current();
	proc->thread = thread;
	proc->stack  = stack;
	strcpy(proc->cmdname, "kernel");

	thread->proc = proc;

	proc_insert(proc);

	sched_add(thread);

	return proc;
}

static void vfork_restore_stack(proc_t* proc) {
	proc_t* parent = proc->parent;
#ifdef VFORK_SAVE_WORDS
	int pinned;
#endif

	if(parent == NULL) return;
#ifdef VFORK_SAVE_WORDS
	{
		int i;

		pinned = 0;
		for(i = 0; i < 9 && !pinned; i++) {
			pinned = vm_pin_range(parent, (void*)proc->vfork_thread_ctx.usp,
					      VFORK_SAVE_WORDS * sizeof(unsigned int), 1) == 0;
			if(!pinned) {
				thread_t* thread = thread_current();
				if(!vm_addr_mapped(parent, (void*)proc->vfork_thread_ctx.usp,
						   VFORK_SAVE_WORDS * sizeof(unsigned int))) break;
				if(thread == NULL || thread->preempt != 0 || intr_nesting != 0) break;
				(void)vm_pressure_relief();
				_sched_yield();
			}
		}
	}
#endif
	sched_preempt_disable();
	pmap_activate(parent->pmap);
	_vfork_restore(&proc->vfork_ctx, &proc->vfork_thread_ctx);
	pmap_activate(proc->pmap);
	sched_preempt_enable();
#ifdef VFORK_SAVE_WORDS
	if(pinned) vm_unpin_range(parent, (void*)proc->vfork_thread_ctx.usp,
				  VFORK_SAVE_WORDS * sizeof(unsigned int));
#endif
}

void proc_exit(int status) {
	thread_t*    thread = thread_current();
	proc_t*	     proc   = thread->proc;
	proc_t*	     parent;
	proc_t*	     dead = NULL;
	int	     vfork;
	proc_t**     link;
	intr_flags_t flags;

	if(proc->vfork) vfork_restore_stack(proc);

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
		if(parent != NULL) parent->thread->context = proc->vfork_thread_ctx;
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
	int	     exiting;
	int	     stopst;

	if(proc == NULL) return -ECHILD;

	proc_sweep();

	flags = spinlock_lock_irqsave(&proc_lock);

	for(;;) {
		children = 0;
		exiting	 = 0;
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
			if(child->state == PROC_ZOMBIE) exiting = 1;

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

		/* SIGCHLD is sent before last thread is gone, WNOHANG must not miss it */
		if(exiting) {
			if(signal_pending_eintr_except(proc, SIGCHLD)) {
				spinlock_unlock_irqrestore(&proc_lock, flags);
				return -EINTR;
			}
			waiter_sleep(&proc->childwait, &proc_lock, flags);
			continue;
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

typedef struct swapslot {
	struct swapslot* next;
	swapgroup_t*	 group;
	swapblock_t*	 owner_block;
	void*		 home;
	size_t		 size;
	proc_t*		 owner;
	proc_t*		 occupant;
	int		 reserved;
	swapblock_t*	 pending_block;
	memblock_t*	 pending_mb;
} swapslot_t;

static swapslot_t* swap_slots;
static int	   swap_slot_is_occupant(proc_t* proc, void* home);

static void swap_slot_remove_block(swapblock_t* block) {
	swapslot_t** link;

	for(link = &swap_slots; *link != NULL;) {
		if((*link)->owner_block == block) {
			swapslot_t* slot = *link;

			*link = slot->next;
			free(slot);
		} else
			link = &(*link)->next;
	}
}

static void swap_slot_clear_occupant(void* home) {
	swapslot_t* slot;

	for(slot = swap_slots; slot != NULL; slot = slot->next) {
		if(slot->home == home) {
			slot->occupant = NULL;
			slot->reserved = 0;
		}
	}
}

static void group_block_drop(swapgroup_t* group, swapblock_t* block) {
	swapblock_t** link;

	for(link = &group->blocks; *link != NULL; link = &(*link)->next) {
		if(*link == block) {
			*link = block->next;
			break;
		}
	}

	swap_slot_remove_block(block);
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

	if(block->borrowed) {
		swap_slot_clear_occupant(block->home);
	} else {
		swap_slot_remove_block(block);
		free(block->home);
	}
	free(block);
}

static memblock_t* memblock_new(swapblock_t* block) {
	memblock_t* mb;

	mb = malloc(sizeof(*mb));
	if(mb == NULL) return NULL;

	mb->arena    = NULL;
	mb->swap_be  = NULL;
	mb->swap_off = -1;
	mb->swap_tmp = 0;

	mb->block = block;
	mb->next  = NULL;

	return mb;
}

static void memblock_free(memblock_t* mb) {
	if(mb == NULL) return;

	free(mb->arena);
	if(mb->swap_off >= 0) swap_extent_free(mb->swap_be, mb->swap_off, mb->block->size);
	free(mb);
}

static int proc_group_add_chunk(proc_t* proc, hchunk_t* chunk) {
	swapblock_t* block;
	memblock_t*  mb;

	block = group_block_new(proc->group, chunk->base, chunk->size, 1);
	if(block == NULL) return -1;
	if(swap_slot_is_occupant(proc, chunk->base)) block->borrowed = 1;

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

void proc_swap_pin(proc_t* proc, int pin) {
	if(proc == NULL) return;
	if(pin) proc->swap_pinned++;
	else if(proc->swap_pinned > 0)
		proc->swap_pinned--;
}

static int memblock_has_copy(memblock_t* mb) {
	return mb->arena != NULL || mb->swap_off >= 0;
}

static void memblock_drop_copy(memblock_t* mb) {
	free(mb->arena);
	mb->arena = NULL;
	if(mb->swap_off >= 0) swap_extent_free(mb->swap_be, mb->swap_off, mb->block->size);
	mb->swap_be  = NULL;
	mb->swap_off = -1;
	mb->swap_tmp = 0;
}

static int memblock_store2(memblock_t* mb, size_t* disk_bytes, int force_disk) {
	int error;

	if(memblock_has_copy(mb)) return 0;
	mb->swap_tmp = 1;
	if(swap_enabled() && (force_disk || swap_low_memory())) {
		error = swap_extent_alloc(mb->block->size, &mb->swap_be, &mb->swap_off);
		if(error == 0) {
			error = swap_extent_write(mb->swap_be, mb->swap_off, mb->block->home, mb->block->size);
			if(error == 0) {
				*disk_bytes += mb->block->size;
				return 0;
			}
			swap_extent_free(mb->swap_be, mb->swap_off, mb->block->size);
			mb->swap_be  = NULL;
			mb->swap_off = -1;
		}
	}
	if(force_disk) {
		mb->swap_tmp = 0;
		return -1;
	}
	mb->arena = malloc(mb->block->size);
	if(mb->arena != NULL) {
		memcpy(mb->arena, mb->block->home, mb->block->size);
		return 0;
	}
	if(swap_enabled()) {
		error = swap_extent_alloc(mb->block->size, &mb->swap_be, &mb->swap_off);
		if(error == 0) {
			error = swap_extent_write(mb->swap_be, mb->swap_off, mb->block->home, mb->block->size);
			if(error == 0) {
				*disk_bytes += mb->block->size;
				return 0;
			}
			swap_extent_free(mb->swap_be, mb->swap_off, mb->block->size);
			mb->swap_be  = NULL;
			mb->swap_off = -1;
		}
	}
	mb->swap_tmp = 0;
	return -1;
}

static int memblock_store(memblock_t* mb, size_t* disk_bytes) {
	return memblock_store2(mb, disk_bytes, 0);
}

static int memblock_load(memblock_t* mb, size_t* disk_bytes) {
	int error;

	if(mb->swap_off >= 0) {
		error = swap_extent_read(mb->swap_be, mb->swap_off, mb->block->home, mb->block->size);
		if(error != 0) return -1;
		*disk_bytes += mb->block->size;
		memblock_drop_copy(mb);
		return 0;
	}
	if(mb->arena != NULL) {
		memcpy(mb->block->home, mb->arena, mb->block->size);
		memblock_drop_copy(mb);
	}
	return 0;
}

static void proc_rollback_store(proc_t* proc) {
	memblock_t* mb;

	if(proc->image_mb != NULL && proc->image_mb->swap_tmp) memblock_drop_copy(proc->image_mb);
	for(mb = proc->memblocks; mb != NULL; mb = mb->next) {
		if(mb->swap_tmp) memblock_drop_copy(mb);
	}
}

static void proc_clear_tmp(proc_t* proc) {
	memblock_t* mb;

	if(proc->image_mb != NULL) proc->image_mb->swap_tmp = 0;
	for(mb = proc->memblocks; mb != NULL; mb = mb->next) mb->swap_tmp = 0;
}

static int proc_swap_to_locked(proc_t* proc) {
	swapgroup_t* group;
	proc_t*	     resident;
	memblock_t*  mb;
	size_t	     disk_bytes = 0;

	group = proc->group;
	if(group == NULL) {
		proc->swap_state = SWAP_RESIDENT;
		return 0;
	}
	if(group->resident == proc && proc->swap_state == SWAP_RESIDENT) return 0;
	if(proc->swap_state == SWAP_SWAPPING_OUT || proc->swap_state == SWAP_SWAPPING_IN) return -1;

	resident = group->resident;
	if(resident != NULL && resident != proc && resident->swap_pinned > 0) return -1;
	{
		swapslot_t* slot;

		for(slot = swap_slots; slot != NULL; slot = slot->next) {
			if(slot->group == group && slot->reserved && slot->occupant != proc) return -1;
		}
	}
	if(resident != NULL && resident != proc) {
		if(resident->swap_state == SWAP_SWAPPING_OUT || resident->swap_state == SWAP_SWAPPING_IN) return -1;
		proc_swap_ref(resident);
		resident->swap_state = SWAP_SWAPPING_OUT;
		if((resident->image_mb != NULL && memblock_store(resident->image_mb, &disk_bytes) != 0)) goto out_fail;
		for(mb = resident->memblocks; mb != NULL; mb = mb->next) {
			if(memblock_store(mb, &disk_bytes) != 0) goto out_fail;
		}
		proc_clear_tmp(resident);
		resident->swap_state = SWAP_SWAPPED;
		group->resident	     = NULL;
		if(disk_bytes > 0) {
			swap_stat_out(disk_bytes);
		}
		proc_swap_unref(resident);
		disk_bytes = 0;
	}

	proc->swap_state = SWAP_SWAPPING_IN;
	if(proc->image_mb != NULL && memblock_load(proc->image_mb, &disk_bytes) != 0) goto in_fail;
	for(mb = proc->memblocks; mb != NULL; mb = mb->next) {
		if(memblock_load(mb, &disk_bytes) != 0) goto in_fail;
	}
	group->resident	 = proc;
	proc->swap_state = SWAP_RESIDENT;
	if(disk_bytes > 0) {
		swap_stat_in(disk_bytes);
	}
	return 0;

out_fail:
	proc_rollback_store(resident);
	resident->swap_state = SWAP_RESIDENT;
	swap_stat_fail();
	proc_swap_unref(resident);
	return -1;

in_fail:
	proc->swap_state = SWAP_SWAPPED;
	swap_stat_fail();
	return -1;
}

int proc_swap_to(proc_t* proc) {
	int error;

	mutex_lock(&swap_lock);
	error = proc_swap_to_locked(proc);
	mutex_unlock(&swap_lock);
	return error;
}

static int proc_swap_evictable(proc_t* proc) {
	proc_t* scan;

	if(proc->pid == 1 || proc->swap_pinned > 0) return 0;
	if(vm_image_owned(proc)) return 0;
	if(proc->state == PROC_ZOMBIE) return 0;
	if(proc->vfork) return 0;
	if(proc->threads != NULL) return 0;
	if(proc->thread == NULL) return 0;
	if(proc->thread->state == THREAD_DEAD || proc->thread->state == THREAD_GONE) return 0;
	if(proc->thread->futex_addr != 0 || proc->thread->clear_child_tid != NULL) return 0;
	if(proc->state != PROC_STOPPED && proc->thread->state != THREAD_WAITING) return 0;
	for(scan = proc_list; scan != NULL; scan = scan->next) {
		if(scan->vfork && scan->parent == proc) return 0;
	}
	return 1;
}

static size_t proc_evict_arena_locked(proc_t* proc) {
	memblock_t* mb;
	size_t	    freed      = 0;
	size_t	    disk_bytes = 0;

	if(proc->swap_state != SWAP_SWAPPED) return 0;
	proc->swap_state = SWAP_SWAPPING_OUT;
	for(mb = proc->memblocks; mb != NULL; mb = mb->next) {
		struct swap_backend* be;
		long		     off;

		if(mb->arena == NULL) continue;
		if(swap_extent_alloc(mb->block->size, &be, &off) != 0) continue;
		if(swap_extent_write(be, off, mb->arena, mb->block->size) != 0) {
			swap_extent_free(be, off, mb->block->size);
			swap_stat_fail();
			continue;
		}
		free(mb->arena);
		mb->arena    = NULL;
		mb->swap_be  = be;
		mb->swap_off = off;
		freed += mb->block->size;
		disk_bytes += mb->block->size;
	}
	if(proc->image_mb != NULL && proc->image_mb->arena != NULL) {
		struct swap_backend* be;
		long		     off;
		memblock_t*	     imb = proc->image_mb;

		if(swap_extent_alloc(imb->block->size, &be, &off) == 0) {
			if(swap_extent_write(be, off, imb->arena, imb->block->size) == 0) {
				free(imb->arena);
				imb->arena    = NULL;
				imb->swap_be  = be;
				imb->swap_off = off;
				freed += imb->block->size;
				disk_bytes += imb->block->size;
			} else {
				swap_extent_free(be, off, imb->block->size);
				swap_stat_fail();
			}
		}
	}
	proc->swap_state = SWAP_SWAPPED;
	if(disk_bytes > 0) {
		swap_stat_evict(disk_bytes);
	}
	return freed;
}

static proc_t* proc_oldest_arena_holder(void) {
	proc_t*	     best = NULL;
	proc_t*	     proc;
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&proc_lock);
	for(proc = proc_list; proc != NULL; proc = proc->next) {
		memblock_t* mb;
		int	    has_arena = 0;

		if(proc->group == NULL || proc->swap_state != SWAP_SWAPPED) continue;
		if(!proc_swap_evictable(proc)) continue;
		if(proc->image_mb != NULL && proc->image_mb->arena != NULL) has_arena = 1;
		for(mb = proc->memblocks; mb != NULL; mb = mb->next) {
			if(mb->arena != NULL) has_arena = 1;
		}
		if(!has_arena) continue;
		if(best == NULL || (long)(proc->swap_last_run - best->swap_last_run) < 0) best = proc;
	}
	if(best != NULL) best->swap_ref++;
	spinlock_unlock_irqrestore(&proc_lock, flags);
	return best;
}

static proc_t* proc_pressure_singleton(void) {
	proc_t*	     best = NULL;
	proc_t*	     proc;
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&proc_lock);
	for(proc = proc_list; proc != NULL; proc = proc->next) {
		if(proc->group != NULL || proc->image == NULL) continue;
		if(proc->swap_state != SWAP_RESIDENT) continue;
		if(!proc_swap_evictable(proc)) continue;
		if(best == NULL || (long)(proc->swap_last_run - best->swap_last_run) < 0) best = proc;
	}
	if(best != NULL) best->swap_ref++;
	spinlock_unlock_irqrestore(&proc_lock, flags);
	return best;
}

static size_t proc_evict_singleton_locked(proc_t* proc) {
	swapgroup_t* group;
	swapblock_t* block;
	memblock_t*  mb;
	hchunk_t*    chunk;
	size_t	     disk_bytes = 0;
	size_t	     total	= 0;

	if(proc->group != NULL || proc->image == NULL) return 0;
	group = malloc(sizeof(*group));
	if(group == NULL) return 0;
	memset(group, 0, sizeof(*group));
	group->members	= 1;
	group->resident = NULL;

	block = group_block_new(group, proc->image, proc->image_size, 1);
	if(block == NULL) goto fail;
	proc->image_mb = memblock_new(block);
	if(proc->image_mb == NULL) goto fail;
	for(chunk = proc->hchunks; chunk != NULL; chunk = chunk->next) {
		block = group_block_new(group, chunk->base, chunk->size, 1);
		if(block == NULL) goto fail;
		mb = memblock_new(block);
		if(mb == NULL) goto fail;
		mb->next	= proc->memblocks;
		proc->memblocks = mb;
	}

	proc->group	 = group;
	proc->swap_state = SWAP_SWAPPING_OUT;
	if(memblock_store2(proc->image_mb, &disk_bytes, 1) != 0) goto fail_store;
	proc->image_mb->swap_tmp = 0;
	for(mb = proc->memblocks; mb != NULL; mb = mb->next) {
		if(memblock_store2(mb, &disk_bytes, 1) != 0) goto fail_store;
		mb->swap_tmp = 0;
	}
	if(disk_bytes == 0) goto fail_store;

	for(mb = proc->memblocks; mb != NULL; mb = mb->next) {
		swapslot_t* slot = malloc(sizeof(*slot));

		if(slot == NULL) continue;
		slot->group	  = group;
		slot->owner_block = mb->block;
		slot->home	  = mb->block->home;
		slot->size	  = mb->block->size;
		slot->owner	  = proc;
		slot->occupant	  = NULL;
		slot->reserved	  = 0;
		slot->next	  = swap_slots;
		swap_slots	  = slot;
		total += mb->block->size;
	}
	{
		swapslot_t* slot = malloc(sizeof(*slot));

		if(slot != NULL) {
			slot->group	  = group;
			slot->owner_block = proc->image_mb->block;
			slot->home	  = proc->image_mb->block->home;
			slot->size	  = proc->image_mb->block->size;
			slot->owner	  = proc;
			slot->occupant	  = NULL;
			slot->reserved	  = 0;
			slot->next	  = swap_slots;
			swap_slots	  = slot;
			total += proc->image_mb->block->size;
		}
	}
	proc->hchunks	 = NULL;
	proc->swap_state = SWAP_SWAPPED;
	swap_stat_evict(disk_bytes);
	return total;

fail_store:
	proc_rollback_store(proc);
	if(proc->image_mb != NULL) memblock_drop_copy(proc->image_mb);
	for(mb = proc->memblocks; mb != NULL; mb = mb->next) memblock_drop_copy(mb);
	proc->group	 = NULL;
	proc->swap_state = SWAP_RESIDENT;
fail:
	while((mb = proc->memblocks) != NULL) {
		proc->memblocks = mb->next;
		group_block_drop(group, mb->block);
		memblock_free(mb);
	}
	if(proc->image_mb != NULL) {
		group_block_drop(group, proc->image_mb->block);
		memblock_free(proc->image_mb);
		proc->image_mb = NULL;
	}
	while(group->blocks != NULL) group_block_drop(group, group->blocks);
	free(group);
	return 0;
}

static void swap_slot_split(swapslot_t* slot, size_t size) {
	swapslot_t* rest;

	if(slot->size <= size + 16384) return;
	rest = malloc(sizeof(*rest));
	if(rest == NULL) return;
	*rest		    = *slot;
	rest->home	    = (char*)slot->home + size;
	rest->size	    = slot->size - size;
	rest->occupant	    = NULL;
	rest->reserved	    = 0;
	rest->pending_block = NULL;
	rest->pending_mb    = NULL;
	rest->next	    = swap_slots;
	swap_slots	    = rest;
	slot->size	    = size;
}

static swapslot_t* swap_slot_find(proc_t* proc, size_t size, int allow_other_group) {
	swapslot_t* slot;
	swapslot_t* best = NULL;

	for(slot = swap_slots; slot != NULL; slot = slot->next) {
		if(slot->occupant != NULL || slot->reserved) continue;
		if(slot->owner == proc) continue;
		if(slot->owner->swap_state != SWAP_SWAPPED) continue;
		if(slot->group->resident != NULL && slot->group->resident != proc) continue;
		if(!allow_other_group && proc->group != NULL && proc->group != slot->group) continue;
		if(slot->size < size) continue;
		if(best == NULL || slot->size < best->size) best = slot;
	}
	return best;
}

void* proc_swap_slot_reserve(proc_t* proc, size_t size) {
	swapslot_t* slot;
	void*	    home = NULL;

	if(proc == NULL || !swap_enabled()) return NULL;
	mutex_lock(&swap_lock);
	slot = swap_slot_find(proc, size, 1);
	if(slot != NULL) {
		slot->pending_block = group_block_new(slot->group, slot->home, size, 1);
		if(slot->pending_block != NULL) {
			slot->pending_block->borrowed = 1;
			slot->pending_mb	      = memblock_new(slot->pending_block);
		}
		if(slot->pending_mb == NULL) {
			if(slot->pending_block != NULL) group_block_drop(slot->group, slot->pending_block);
			slot->pending_block = NULL;
			slot		    = NULL;
		} else {
			swap_slot_split(slot, size);
			slot->occupant = proc;
			slot->reserved = 1;
			home	       = slot->home;
		}
	}
	mutex_unlock(&swap_lock);
	return home;
}

void proc_swap_slot_release(proc_t* proc, void* home) {
	swapslot_t* slot;

	mutex_lock(&swap_lock);
	for(slot = swap_slots; slot != NULL; slot = slot->next) {
		if(slot->home == home && slot->occupant == proc && slot->reserved) {
			if(slot->pending_mb != NULL) memblock_free(slot->pending_mb);
			if(slot->pending_block != NULL) group_block_drop(slot->group, slot->pending_block);
			slot->pending_mb    = NULL;
			slot->pending_block = NULL;
			slot->occupant	    = NULL;
			slot->reserved	    = 0;
		}
	}
	mutex_unlock(&swap_lock);
}

int proc_swap_slot_commit_exec(proc_t* proc, void* home, size_t size) {
	swapslot_t*  slot;
	swapblock_t* block;
	memblock_t*  mb;

	mutex_lock(&swap_lock);
	for(slot = swap_slots; slot != NULL; slot = slot->next) {
		if(slot->home == home && slot->occupant == proc && slot->reserved) break;
	}
	if(slot == NULL) {
		mutex_unlock(&swap_lock);
		return -1;
	}
	block = slot->pending_block;
	mb    = slot->pending_mb;
	if(block == NULL || mb == NULL) goto fail;
	slot->pending_block = NULL;
	slot->pending_mb    = NULL;
	proc->group	    = slot->group;
	proc->image_mb	    = mb;
	slot->group->members++;
	slot->group->dissolve_pending = 0;
	slot->group->resident	      = proc;
	proc->swap_state	      = SWAP_RESIDENT;
	slot->reserved		      = 0;
	mutex_unlock(&swap_lock);
	return 0;

fail:
	slot->occupant = NULL;
	slot->reserved = 0;
	mutex_unlock(&swap_lock);
	return -1;
}

int proc_swap_pressure(void) {
	size_t total = 0;
	int    first = 1;

	if(!swap_enabled()) return 0;
	proc_swap_pin(proc_current(), 1);
	mutex_lock(&swap_lock);
	while(first || swap_low_memory()) {
		proc_t* victim;
		size_t	freed;

		first  = 0;
		victim = proc_oldest_arena_holder();
		if(victim == NULL) break;
		freed = proc_evict_arena_locked(victim);
		proc_swap_unref(victim);
		if(freed == 0) break;
		total += freed;
	}
	if(total == 0) {
		proc_t* victim = proc_pressure_singleton();

		if(victim != NULL) {
			total = proc_evict_singleton_locked(victim);
			proc_swap_unref(victim);
		}
	}
	mutex_unlock(&swap_lock);
	proc_swap_pin(proc_current(), 0);
	return (int)total;
}

static void proc_group_dissolve_locked(proc_t* last) {
	swapgroup_t* group = last->group;

	if(group == NULL || group->members != 1) return;
	last->swap_state = SWAP_SWAPPING_IN;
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
	last->group	 = NULL;
	last->swap_state = SWAP_RESIDENT;
	free(group);
}

int proc_swap_service(void) {
	proc_t*	     proc;
	proc_t*	     candidate = NULL;
	intr_flags_t flags;
	int	     pending = 0;

	mutex_lock(&swap_lock);
	flags = spinlock_lock_irqsave(&proc_lock);
	for(proc = proc_list; proc != NULL; proc = proc->next) {
		swapgroup_t* group = proc->group;

		if(group == NULL || !group->dissolve_pending || group->members != 1) continue;
		if(proc->state == PROC_ZOMBIE) continue;
		candidate = proc;
		candidate->swap_ref++;
		break;
	}
	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(candidate != NULL && candidate->swap_pinned > 0) {
		proc_swap_unref(candidate);
		mutex_unlock(&swap_lock);
		return -1;
	}
	if(candidate != NULL) {
		swapgroup_t* group = candidate->group;

		if(group != NULL && group->dissolve_pending && group->members == 1 && group->resident != candidate) {
			if(proc_swap_to_locked(candidate) != 0) pending = 1;
		}
		group = candidate->group;
		if(!pending && group != NULL && group->dissolve_pending && group->members == 1) {
			if(candidate->state != PROC_STOPPED && (candidate->thread == NULL || candidate->thread->state != THREAD_WAITING)) {
				pending = 1;
			} else {
				proc_group_dissolve_locked(candidate);
				proc_swap_unref(candidate);
				mutex_unlock(&swap_lock);
				return 1;
			}
		}
		proc_swap_unref(candidate);
		if(pending) {
			mutex_unlock(&swap_lock);
			return -1;
		}
	}
	if(swap_enabled() && swap_low_memory()) {
		proc_t* victim = proc_oldest_arena_holder();

		if(victim != NULL) {
			size_t freed = proc_evict_arena_locked(victim);

			proc_swap_unref(victim);
			if(freed > 0) {
				mutex_unlock(&swap_lock);
				return 1;
			}
		}
		victim = swap_slots == NULL ? proc_pressure_singleton() : NULL;
		if(victim != NULL) {
			size_t freed = proc_evict_singleton_locked(victim);

			proc_swap_unref(victim);
			if(freed > 0) {
				mutex_unlock(&swap_lock);
				return 1;
			}
		}
	}
	mutex_unlock(&swap_lock);
	return 0;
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
	proc->swap_state = SWAP_RESIDENT;

	if(--group->members == 0) {
		free(group);
		sched_preempt_enable();
		return;
	}
	if(group->members != 1) {
		sched_preempt_enable();
		return;
	}

	group->dissolve_pending = 1;
	for(last = proc_list; last != NULL; last = last->next) {
		if(last->group == group) break;
	}
	sched_preempt_enable();
	sched_swap_wakeup();
}

void proc_hchunk_free_all(proc_t* proc) {
	hchunk_t* chunk;

	vm_space_free(proc);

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

static int swap_slot_is_occupant(proc_t* proc, void* home) {
	swapslot_t* slot;

	for(slot = swap_slots; slot != NULL; slot = slot->next) {
		if(slot->home == home && slot->occupant == proc && !slot->reserved) return 1;
	}
	return 0;
}

static void* proc_swap_slot_halloc(proc_t* proc, size_t size) {
	swapslot_t* slot;
	void*	    home = NULL;

	if(proc == NULL || !swap_enabled()) return NULL;
	mutex_lock(&swap_lock);
	slot = swap_slot_find(proc, size, 0);
	if(slot != NULL) {
		if(proc->group == NULL) {
			proc->group = slot->group;
			slot->group->members++;
			slot->group->dissolve_pending = 0;
			slot->group->resident	      = proc;
			proc->swap_state	      = SWAP_RESIDENT;
		}
		swap_slot_split(slot, size);
		slot->occupant = proc;
		slot->reserved = 0;
		home	       = slot->home;
	}
	mutex_unlock(&swap_lock);
	return home;
}

static void proc_swap_slot_halloc_fail(proc_t* proc, void* base) {
	swapslot_t* slot;
	int	    was_slot = 0;

	mutex_lock(&swap_lock);
	for(slot = swap_slots; slot != NULL; slot = slot->next) {
		if(slot->home == base && slot->occupant == proc) {
			slot->occupant = NULL;
			slot->reserved = 0;
			was_slot       = 1;
		}
	}
	mutex_unlock(&swap_lock);
	if(!was_slot) free(base);
}

void* proc_hchunk_alloc(proc_t* proc, size_t size) {
	hchunk_t* chunk;
	char*	  base;
	size_t	  granted;

	if(proc == NULL || size == 0) return NULL;

	if(vm_paged_proc(proc)) return vm_halloc(proc, size);

	granted = (size + HALLOC_UNIT - 1) & ~(size_t)(HALLOC_UNIT - 1);

	base = NULL;
	proc_swap_pin(proc, 1);
	base = malloc(sizeof(hchunk_t) + granted);
	while(base == NULL && proc_swap_pressure() > 0) {
		base = malloc(sizeof(hchunk_t) + granted);
		if(base == NULL) base = proc_swap_slot_halloc(proc, sizeof(hchunk_t) + granted);
	}
	if(base == NULL) base = proc_swap_slot_halloc(proc, sizeof(hchunk_t) + granted);
	if(base == NULL) {
		proc_swap_pin(proc, 0);
		return NULL;
	}

	memset(base + sizeof(hchunk_t), 0, granted);

	chunk	      = (hchunk_t*)base;
	chunk->next   = proc->hchunks;
	chunk->base   = base;
	chunk->size   = sizeof(hchunk_t) + granted;
	proc->hchunks = chunk;

	if(proc->pmap != pmap_kernel() && pmap_map_user(proc->pmap, base, chunk->size) != 0) {
		proc->hchunks = chunk->next;
		proc_swap_slot_halloc_fail(proc, base);
		proc_swap_pin(proc, 0);
		return NULL;
	}

	if(proc->group != NULL && proc->image_mb == NULL) {
		swapblock_t* block = group_block_new(proc->group, proc->image, proc->image_size, 1);
		memblock_t*  mb	   = block != NULL ? memblock_new(block) : NULL;

		if(mb == NULL) {
			if(block != NULL) group_block_drop(proc->group, block);
			if(proc->pmap != pmap_kernel()) pmap_unmap_user(proc->pmap, base, chunk->size);
			proc->hchunks = chunk->next;
			proc_swap_slot_halloc_fail(proc, base);
			proc_swap_pin(proc, 0);
			return NULL;
		}
		proc->image_mb = mb;
	}
	if(proc->group != NULL && proc_group_add_chunk(proc, chunk) != 0) {
		if(proc->pmap != pmap_kernel()) pmap_unmap_user(proc->pmap, base, chunk->size);

		proc->hchunks = chunk->next;
		proc_swap_slot_halloc_fail(proc, base);
		proc_swap_pin(proc, 0);
		return NULL;
	}

	proc_swap_pin(proc, 0);
	return base + sizeof(hchunk_t);
}

int sys_halloc(int size) {
	void* base;

	if(size <= 0) return -EINVAL;

	base = proc_hchunk_alloc(proc_current(), (size_t)size);

	return base != NULL ? (int)(paddr_t)base : -ENOMEM;
}

int sys_mmap(int fd, size_t span, const struct mmap_seg* segs, int nsegs) {
	struct mmap_seg ksegs[MMAP_MAX_SEGS];
	struct vnode*	vnode;
	void*		base;
	int		error;

	if(span == 0 || segs == NULL || nsegs <= 0 || nsegs > MMAP_MAX_SEGS) return -EINVAL;
	error = copyin(ksegs, segs, sizeof(*ksegs) * (size_t)nsegs);
	if(error != 0) return -error;
	vnode = file_vnode_hold(fd);
	if(vnode == NULL) return -EBADF;
	if(vnode->type == VNODE_CHR) {
		struct cdevsw* sw = cdev_lookup(DEVICE_MAJOR(vnode->rdev));
		if(sw != NULL && sw->mmap != NULL) {
			unsigned int phys;
			unsigned int size;
			int	     error = sw->mmap(vnode->rdev, &phys, &size);
			if(error != 0) {
				vnode_put(vnode);
				return -error;
			}
			if(span > size) {
				vnode_put(vnode);
				return -EINVAL;
			}
			base = vm_mmap_device(proc_current(), phys, span);
			vnode_put(vnode);
			if(base != NULL) return (int)(paddr_t)base;
			return vm_paged_proc(proc_current()) ? -ENOMEM : -ENOSYS;
		}
	}
	base = vm_mmap(proc_current(), vnode, span, ksegs, nsegs);
	vnode_put(vnode);
	if(base != NULL) return (int)(paddr_t)base;
	return vm_paged_proc(proc_current()) ? -ENOMEM : -ENOSYS;
}

int sys_munmap(void* ptr) {
	if(ptr == NULL) return -EINVAL;
	return vm_munmap(proc_current(), ptr) ? 0 : -EINVAL;
}

int sys_hfree(void* ptr) {
	proc_t*	     proc = proc_current();
	hchunk_t*    chunk;
	hchunk_t**   clink;
	memblock_t** mlink;

	if(proc == NULL || ptr == NULL) return -EINVAL;

	if(vm_hfree(proc, ptr)) return 0;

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

	vfork_restore_stack(proc);

	sched_preempt_disable();

	flags	    = spinlock_lock_irqsave(&proc_lock);
	proc->vfork = 0;
	if(proc->parent != NULL) proc->parent->thread->context = proc->vfork_thread_ctx;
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
		proc_swap_pin(parent, 0);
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
	strcpy(child->cmdname, parent->cmdname);
	memcpy(child->rlimit, parent->rlimit, sizeof(child->rlimit));

	child->pmap = parent->pmap;
	pmap_ref(child->pmap);

	proc_insert(child);

	_vfork_context(&child->vfork_thread_ctx, iregs, child->pid);
#ifdef VFORK_SAVE_WORDS
	{
		int i;
		int pinned = 0;

		for(i = 0; i < 9 && !pinned; i++) {
			pinned = vm_pin_range(parent, (void*)iregs->usp,
					      VFORK_SAVE_WORDS * sizeof(unsigned int), 0) == 0;
			if(!pinned) {
				thread_t* thread = thread_current();
				if(!vm_addr_mapped(parent, (void*)iregs->usp,
						   VFORK_SAVE_WORDS * sizeof(unsigned int))) break;
				if(thread == NULL || thread->preempt != 0 || intr_nesting != 0) break;
				(void)vm_pressure_relief();
				_sched_yield();
			}
		}
		_vfork_save(&child->vfork_ctx, iregs);
		if(pinned) vm_unpin_range(parent, (void*)iregs->usp,
					  VFORK_SAVE_WORDS * sizeof(unsigned int));
	}
#else
	_vfork_save(&child->vfork_ctx, iregs);
#endif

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
	int	     paged;

	if(parent == NULL) return -ESRCH;
	if(parent->image == NULL) return -ENOSYS;

	if(swap_enabled() && swap_low_memory()) proc_swap_pressure();
	proc_swap_pin(parent, 1);

	child = proc_alloc();
	if(child == NULL) return -ENOMEM;

	cthread = malloc(sizeof(*cthread));
	if(cthread == NULL) {
		free(child);
		proc_swap_pin(parent, 0);
		return -ENOMEM;
	}
	memset(cthread, 0, sizeof(*cthread));

	if(_thread_fpu_inherit(cthread, thread_current()) != 0) {
		free(cthread);
		free(child);
		proc_swap_pin(parent, 0);
		return -ENOMEM;
	}

	paged	= vm_paged_proc(parent) && vm_image_owned(parent);
	forming = !paged && parent->group == NULL;
	group	= NULL;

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
	} else if(!paged) {
		group = parent->group;
	}

	child->group	  = group;
	child->image	  = parent->image;
	child->image_size = parent->image_size;

	if(paged) goto paged_child;

	block		= parent->image_mb->block;
	child->image_mb = memblock_new(block);
	if(child->image_mb == NULL) goto fail_child;
	block->refs++;
	{
		size_t disk_bytes = 0;

		if(memblock_store(child->image_mb, &disk_bytes) != 0) goto fail_child;
		child->image_mb->swap_tmp = 0;
		if(disk_bytes > 0) {
			swap_stat_out(disk_bytes);
		}
	}

	mblink = &child->memblocks;
	for(mb = parent->memblocks; mb != NULL; mb = mb->next) {
		memblock_t* nmb = memblock_new(mb->block);

		if(nmb == NULL) goto fail_child;

		mb->block->refs++;
		*mblink = nmb;
		mblink	= &nmb->next;
		{
			size_t disk_bytes = 0;

			if(memblock_store(nmb, &disk_bytes) != 0) goto fail_child;
			nmb->swap_tmp = 0;
			if(disk_bytes > 0) {
				swap_stat_out(disk_bytes);
			}
		}
	}

	child->pmap = pmap_create();
	if(child->pmap == NULL) goto fail_child;

	if(!paged && pmap_map_user(child->pmap, child->image, child->image_size) != 0) goto fail_child;

	for(mb = child->memblocks; mb != NULL; mb = mb->next) {
		if(pmap_map_user(child->pmap, mb->block->home, mb->block->size) != 0) goto fail_child;
	}

paged_child:
	if(child->pmap == NULL || child->pmap == pmap_kernel()) {
		child->pmap = pmap_create();
		if(child->pmap == NULL) goto fail_child;
	}
	if(vm_fork(parent, child) != 0) goto fail_child;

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
	if(group != NULL) {
		group->members++;
		group->dissolve_pending = 0;
		child->swap_state	= SWAP_SWAPPED;
	}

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
	strcpy(child->cmdname, parent->cmdname);
	memcpy(child->rlimit, parent->rlimit, sizeof(child->rlimit));

	sched_preempt_disable();
	proc_insert(child);

	sched_add(cthread);

	sched_preempt_enable();
	proc_swap_pin(parent, 0);

	return child->pid;

fail_child:
	vm_space_free(child);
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
	proc_swap_pin(parent, 0);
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
	proc_t* fired[16];
	proc_t* proc;
	int	nfired;
	int	i;

	if(!spinlock_trylock(&proc_lock)) return;

	nfired = 0;
	for(proc = proc_list; proc != NULL; proc = proc->next) {
		if(!proc->alarm_armed) continue;
		if((long)(ticks - proc->alarm_deadline) < 0) continue;

		proc->alarm_armed = 0;

		signal_post_locked(proc, SIGALRM);

		if(nfired < 16) fired[nfired++] = proc;
	}

	spinlock_unlock(&proc_lock);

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

int signal_pending_eintr_except(proc_t* proc, int except) {
	int sig;

	if(proc == NULL || proc->sig_active != 0) return 0;

	for(sig = 1; sig < NSIG; sig++) {
		if(sig == except) continue;
		if(!(proc->sig_pending & (1U << sig))) continue;

		if(sig != SIGKILL && sig != SIGSTOP && (proc->sig_mask & (1U << sig))) continue;

		if(signal_actionable(proc, sig)) return 1;
	}

	return 0;
}

int signal_pending_eintr(proc_t* proc) {
	return signal_pending_eintr_except(proc, 0);
}

void signal_deliver(struct iregs* iregs) {
	proc_t* proc;
	sig_t	handler;
	int	sig;

	proc = proc_current();

	if(proc == NULL) return;

	if(proc->sig_active != 0) {
		if(proc->sigsusp) {
			proc->sig_mask = proc->sigsusp_mask;
			proc->sigsusp  = 0;
		}
		return;
	}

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

static void procinfo_tty_name(dev_t dev, char* name, size_t size) {
	unsigned int i;
	unsigned int n;
	dev_t	     found;

	name[0] = '\0';
	if(dev == DEVICE_ERROR) return;
	if(DEVICE_MAJOR(dev) == CDEV_MAJOR_PTYSLAVE) {
		snprintf(name, size, "pts/%u", DEVICE_MINOR(dev));
		return;
	}
	n = cdev_device_count();
	for(i = 0; i < n; i++) {
		if(cdev_device_at(i, &found, name, size) != 0) continue;
		if(found == dev) return;
	}
	name[0] = '\0';
}

static void procinfo_fill(proc_t* proc, struct procinfo* info) {
	thread_t*	  thread;
	hchunk_t*	  chunk;
	struct vm_region* region;
	int		  i;
	int		  runnable;

	memset(info, 0, sizeof(*info));
	info->pid	 = proc->pid;
	info->ppid	 = proc->parent != NULL ? proc->parent->pid : 0;
	info->pgid	 = proc->pgid;
	info->sid	 = proc->sid;
	info->ruid	 = proc->ruid;
	info->euid	 = proc->euid;
	info->rgid	 = proc->rgid;
	info->egid	 = proc->egid;
	info->nice	 = proc->nice;
	info->tty	 = proc->ctty;
	info->start_time = proc->start_time;
	info->cpu_ticks	 = sched_proc_ticks(proc);
	info->hz	 = hz;
	strcpy(info->cmdname, proc->cmdname);
	strcpy(info->login, proc->login_name);
	procinfo_tty_name(proc->ctty, info->tty_name, sizeof(info->tty_name));

	runnable       = 0;
	info->nthreads = 0;
	if(proc->thread != NULL) {
		info->nthreads++;
		if(proc->thread->state == THREAD_RUNNING || proc->thread->state == THREAD_READY) runnable = 1;
	}
	for(thread = proc->threads; thread != NULL; thread = thread->proc_next) {
		info->nthreads++;
		if(thread->state == THREAD_RUNNING || thread->state == THREAD_READY) runnable = 1;
	}
	if(proc->state == PROC_ZOMBIE) {
		info->state = PROCINFO_ZOMBIE;
	} else if(proc->state == PROC_STOPPED) {
		info->state = PROCINFO_STOP;
	} else if(runnable) {
		info->state = PROCINFO_RUN;
	} else {
		info->state = PROCINFO_SLEEP;
	}

	if(proc->state == PROC_ZOMBIE) return;
	if(vm_paged_proc(proc) && proc->vmspace != NULL) {
		for(region = proc->vmspace->regions; region != NULL; region = region->next) {
			info->vsz += (unsigned long)region->size;
			for(i = 0; i < region->npages; i++) {
				if(region->entries[i].state == 1) info->rss += VM_PAGE_SIZE;
			}
		}
	} else {
		info->vsz = (unsigned long)proc->image_size;
		for(chunk = proc->hchunks; chunk != NULL; chunk = chunk->next) info->vsz += (unsigned long)chunk->size;
		info->rss = proc->swap_state == SWAP_SWAPPED ? 0 : info->vsz;
	}
}

int sys_getprocents(struct procinfo* buf, int max, int* count) {
	struct procinfo* infos;
	proc_t*		 proc;
	intr_flags_t	 flags;
	int		 total;
	int		 copied;
	int		 want;
	int		 tries;
	int		 error;

	if(count == NULL || max < 0) return -EINVAL;
	if(buf == NULL) {
		flags = spinlock_lock_irqsave(&proc_lock);
		total = 0;
		for(proc = proc_list; proc != NULL; proc = proc->next) total++;
		spinlock_unlock_irqrestore(&proc_lock, flags);
		error = copyout(count, &total, sizeof(total));
		return error != 0 ? -error : 0;
	}

	infos  = NULL;
	copied = 0;
	want   = 0;
	total  = 0;
	for(tries = 0; tries < 4; tries++) {
		flags = spinlock_lock_irqsave(&proc_lock);
		total = 0;
		for(proc = proc_list; proc != NULL; proc = proc->next) total++;
		spinlock_unlock_irqrestore(&proc_lock, flags);

		want = total < max ? total : max;
		if(want == 0) break;
		infos = malloc(sizeof(*infos) * (size_t)want);
		if(infos == NULL) return -ENOMEM;

		flags  = spinlock_lock_irqsave(&proc_lock);
		total  = 0;
		copied = 0;
		for(proc = proc_list; proc != NULL; proc = proc->next) {
			if(copied < want) procinfo_fill(proc, &infos[copied++]);
			total++;
		}
		spinlock_unlock_irqrestore(&proc_lock, flags);

		if(total <= want || want >= max) break;
		free(infos);
		infos = NULL;
	}

	if(infos != NULL && copied > 0) {
		error = copyout(buf, infos, sizeof(*infos) * (size_t)copied);
		free(infos);
		if(error != 0) return -error;
	} else {
		free(infos);
	}
	error = copyout(count, &total, sizeof(total));
	return error != 0 ? -error : 0;
}
