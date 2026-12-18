#ifndef __SYS_FUTEX_H__
#define __SYS_FUTEX_H__

#define FUTEX_WAIT	     0
#define FUTEX_WAKE	     1
#define FUTEX_PRIVATE_FLAG   128
#define FUTEX_CLOCK_REALTIME 256
#define FUTEX_CMD_MASK	     127

#define FUTEX_WAIT_PRIVATE (FUTEX_WAIT | FUTEX_PRIVATE_FLAG)
#define FUTEX_WAKE_PRIVATE (FUTEX_WAKE | FUTEX_PRIVATE_FLAG)

#ifndef __KERNEL__
struct timespec;

int __futex_wait(volatile int* uaddr, int val, const struct timespec* timeout);
int __futex_wake(volatile int* uaddr, int count);
#endif

#endif
