#include <sys/proc.h>
#include <sys/errno.h>
#include <sys/syscall.h>
#include <sys/file.h>
#include <sys/sched.h>
#include <sys/spinlock.h>
#include <sys/types.h>
#include <sys/uaccess.h>

#include <stddef.h>
#include <string.h>
#include <stdlib.h>

#define PROC_STACK_SIZE 4096

static spinlock_t proc_lock;
static proc_t*	  proc_list;
static pid_t	  proc_nextpid;

void proc_init(void) {
	spinlock_init(&proc_lock);

	proc_list    = NULL;
	proc_nextpid = 1;
}

proc_t* proc_current(void) {
	thread_t* thread = thread_current();

	if(thread == NULL) return NULL;

	return thread->proc;
}

static proc_t* proc_alloc(void) {
	proc_t* proc;

	proc = malloc(sizeof(*proc));
	if(proc == NULL) return NULL;

	memset(proc, 0, sizeof(*proc));

	waiter_init(&proc->childwait);
	waiter_init(&proc->vforkwait);

	proc->state = PROC_ALIVE;
	proc->umask = 022;
	strcpy(proc->cwd, "/");

	return proc;
}

static void proc_insert(proc_t* proc) {
	intr_flags_t flags;

	flags = spinlock_lock_irqsave(&proc_lock);

	proc->pid  = proc_nextpid++;
	proc->next = proc_list;
	proc_list  = proc;

	spinlock_unlock_irqrestore(&proc_lock, flags);
}

static void proc_free(proc_t* proc) {
	proc_hchunk_free_all(proc);
	if(proc->old_image != NULL) free(proc->old_image);
	if(proc->image != NULL) free(proc->image);
	if(proc->stack != NULL) free(proc->stack);
	free(proc->thread);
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

		if(proc->parent == NULL && proc->state == PROC_ZOMBIE && proc->thread != current && proc->thread->state == THREAD_DEAD) {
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

	for(link = &proc_list; *link != NULL;) {
		proc_t* child = *link;

		if(child->parent == proc) {
			child->parent = NULL;

			if(child->state == PROC_ZOMBIE && child->thread->state == THREAD_DEAD && child->thread != thread) {
				*link	    = child->next;
				child->next = dead;
				dead	    = child;
				continue;
			}
		}

		link = &child->next;
	}

	spinlock_unlock_irqrestore(&proc_lock, flags);

	proc_free_list(dead);

	flags	      = _intr_save();
	thread->state = THREAD_DEAD;

	if(parent != NULL) waiter_wakeup(&parent->childwait);
	if(vfork) {
		if(parent != NULL) {
			_vfork_restore(&proc->vfork_ctx, &proc->vfork_thread_ctx);
			parent->thread->context = proc->vfork_thread_ctx;
		}
		waiter_wakeup(&proc->vforkwait);
	}

	_intr_restore(flags);

	thread_exit();

	while(1);
}

int sys_exit(int status) {
	if(proc_current() != NULL) proc_exit(status);

	thread_exit();

	return 0;
}

static int wait_common(pid_t target, int* status) {
	proc_t*	     proc = proc_current();
	proc_t*	     zombie;
	proc_t**     link;
	intr_flags_t flags;
	pid_t	     pid;
	int	     children;

	if(proc == NULL) return -ECHILD;

	proc_sweep();

	flags = spinlock_lock_irqsave(&proc_lock);

	for(;;) {
		children = 0;
		zombie	 = NULL;

		for(link = &proc_list; *link != NULL; link = &(*link)->next) {
			proc_t* child = *link;

			if(child->parent != proc) continue;
			if(target != -1 && child->pid != target) continue;

			children = 1;

			if(child->state == PROC_ZOMBIE) {
				zombie = child;
				break;
			}
		}

		if(zombie != NULL) {
			*link	     = zombie->next;
			zombie->next = NULL;
			break;
		}

		if(signal_pending_eintr(proc)) {
			spinlock_unlock_irqrestore(&proc_lock, flags);
			return -EINTR;
		}

		if(!children) {
			spinlock_unlock_irqrestore(&proc_lock, flags);
			return -ECHILD;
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
	return wait_common(-1, status);
}

int sys_waitpid(pid_t pid, int* status, int options) {
	if(pid == 0 || pid < -1) return -EINVAL;

	return wait_common(pid, status);
}

int sys_brk(void* addr) {
	proc_t* proc = proc_current();

	if(proc == NULL || proc->brk_max == NULL) return -ENOMEM;

	if(addr == NULL) return (int)proc->brk;

	if((char*)addr < (char*)proc->brk_base || (char*)addr > (char*)proc->brk_max) return -ENOMEM;

	proc->brk = addr;

	return (int)proc->brk;
}

void proc_hchunk_free_all(proc_t* proc) {
	hchunk_t* chunk;

	while((chunk = proc->hchunks) != NULL) {
		proc->hchunks = chunk->next;
		free(chunk->base);
	}
}

int sys_halloc(int size) {
	proc_t*	  proc = proc_current();
	hchunk_t* chunk;
	char*	  base;
	size_t	  granted;

	if(proc == NULL) return -ENOMEM;
	if(size <= 0) return -EINVAL;

	granted = ((size_t)size + HALLOC_UNIT - 1) & ~(size_t)(HALLOC_UNIT - 1);

	base = malloc(sizeof(hchunk_t) + granted);
	if(base == NULL) return -ENOMEM;

	memset(base + sizeof(hchunk_t), 0, granted);

	chunk	      = (hchunk_t*)base;
	chunk->next   = proc->hchunks;
	chunk->base   = base;
	proc->hchunks = chunk;

	return (int)(base + sizeof(hchunk_t));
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

	cthread->state	    = THREAD_WAITING;
	cthread->stack_base = parent->thread->stack_base;
	cthread->stack_size = parent->thread->stack_size;
	cthread->quantum    = SCHED_QUANTUM;
	cthread->proc	    = child;

	_vfork_context(&cthread->context, iregs, 0);

	child->parent = parent;
	child->thread = cthread;
	child->vfork  = 1;

	file_fork_proc(parent, child);
	strcpy(child->cwd, parent->cwd);
	memcpy(child->sighand, parent->sighand, sizeof(child->sighand));

	proc_insert(child);

	_vfork_context(&child->vfork_thread_ctx, iregs, child->pid);
	_vfork_save(&child->vfork_ctx, iregs);

	flags = spinlock_lock_irqsave(&proc_lock);

	sched_add(cthread);

	while(child->vfork) waiter_sleep(&child->vforkwait, &proc_lock, flags);
	spinlock_unlock_irqrestore(&proc_lock, flags);

	return child->pid;
}

int sys_getpid(void) {
	proc_t* proc;

	if((proc = proc_current()) != NULL) return proc->pid;

	return 0;
}

int sys_signal(int sig, sig_t handler) {
	proc_t* proc;
	sig_t	old;

	if(sig <= 0 || sig >= NSIG) return -EINVAL;
	if(sig == SIGKILL || sig == SIGSTOP) return -EINVAL;

	proc = proc_current();
	if(proc == NULL) return -ESRCH;

	old		   = proc->sighand[sig];
	proc->sighand[sig] = handler;

	return (int)old;
}

int sys_kill(pid_t pid, int sig) {
	proc_t*	     target;
	intr_flags_t flags;
	int	     found;

	if(sig < 0 || sig >= NSIG) return -EINVAL;

	flags = spinlock_lock_irqsave(&proc_lock);

	found  = 0;
	target = NULL;
	for(target = proc_list; target != NULL; target = target->next) {
		if(target->pid == pid) {
			found = 1;
			break;
		}
	}

	if(found && sig != 0) target->sig_pending |= (1U << sig);

	spinlock_unlock_irqrestore(&proc_lock, flags);

	if(found && sig != 0 && target->thread != NULL) sched_wakeup(target->thread);

	if(!found) return -ESRCH;

	return 0;
}

void proc_post_signal(proc_t* proc, int sig) {
	intr_flags_t flags;

	if(proc == NULL || sig <= 0 || sig >= NSIG) return;

	flags = spinlock_lock_irqsave(&proc_lock);

	proc->sig_pending |= (1U << sig);

	spinlock_unlock_irqrestore(&proc_lock, flags);
}

static void proc_exit_signal(int sig) {
	proc_t* proc;

	proc = proc_current();

	if(proc != NULL) proc->sigdeath = sig;

	proc_exit(0);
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

	if(handler == SIG_DFL) return signal_is_fatal_default(sig);

	return 1;
}

int signal_pending_eintr(proc_t* proc) {
	int sig;

	if(proc == NULL || proc->sig_active != 0) return 0;

	for(sig = 1; sig < NSIG; sig++) {
		if(!(proc->sig_pending & (1U << sig))) continue;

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
		}

		return;
	}
}

int sys_sigreturn(void) {
	proc_t* proc;

	proc = proc_current();

	if(proc == NULL || proc->sig_active == 0) return -EINVAL;

	*(unsigned int*)(proc->sigsave_pfp + 8) = proc->sigsave_rip;

	proc->sig_active = 0;

	return (int)proc->sigsave_g0;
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
