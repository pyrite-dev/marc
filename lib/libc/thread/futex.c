#include <sys/futex.h>
#include <sys/syscall.h>

int __futex_wait(volatile int* uaddr, int val, const struct timespec* timeout) {
	int r;

	r = (int)_syscall(SYS_futex, (reg_t)uaddr, FUTEX_WAIT, (reg_t)val, (reg_t)timeout, 0, 0);
	if(r < 0) return r;
	return 0;
}

int __futex_wake(volatile int* uaddr, int count) {
	int r;

	r = (int)_syscall(SYS_futex, (reg_t)uaddr, FUTEX_WAKE, (reg_t)count, 0, 0, 0);
	if(r < 0) return r;
	return r;
}
