#include <sys/atomic.h>
#include <sys/errno.h>
#include <sys/proc.h>
#include <sys/spinlock.h>
#include <sys/vm.h>

#include <machine/param.h>
#include <stddef.h>

static spinlock_t atomic_lock;

int sys_atomic(volatile int* uaddr, int op, int val, int val2) {
	intr_flags_t flags;
	int	     pinned;
	int	     cur;
	int	     result;

	if(uaddr == NULL || ((unsigned int)uaddr & 3) != 0) return -EINVAL;
	if((unsigned int)uaddr >= VM_USER_TOP) return -EFAULT;
	if(op != ATOMIC_CAS && op != ATOMIC_ADD) return -EINVAL;

	pinned = vm_pin_range(proc_current(), (const void*)uaddr, sizeof(int), 1) == 0;

	flags  = spinlock_lock_irqsave(&atomic_lock);
	cur    = *uaddr;
	result = cur;
	if(op == ATOMIC_CAS) {
		if(cur == val) {
			*uaddr = val2;
			result = 1;
		} else {
			result = 0;
		}
	} else {
		*uaddr = cur + val;
	}
	spinlock_unlock_irqrestore(&atomic_lock, flags);

	if(pinned) vm_unpin_range(proc_current(), (const void*)uaddr, sizeof(int));
	return result;
}
