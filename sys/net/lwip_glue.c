#include <sys/mutex.h>
#include <sys/sched.h>
#include <sys/thread.h>
#include <sys/time.h>

#include <lwip/init.h>
#include <lwip/sys.h>
#include <lwip/timeouts.h>

#include <net/netdev.h>

#include "lwip_glue.h"

#include <stddef.h>

#define NET_THREAD_STACK 8192

static char	  net_stack[NET_THREAD_STACK];
static thread_t	  net_thread;
static mutex_t	  net_lock;

static int net_initialized;
static int net_started;

unsigned int lwip_rand(void) {
	static unsigned int seed = 0x12345678;

	seed = seed * 1103515245U + 12345U + (unsigned int)ticks;

	return seed;
}

u32_t sys_now(void) {
	if(hz == 0) return 0;

	return (u32_t)((ticks * 1000UL) / (unsigned long)hz);
}

void net_lwip_lock(void) {
	mutex_lock(&net_lock);
}

void net_lwip_unlock(void) {
	mutex_unlock(&net_lock);
}

static void net_thread_entry(void* arg) {
	(void)arg;

	for(;;) {
		unsigned long delay;

		net_lwip_lock();
		sys_check_timeouts();
		netdev_poll_all();
		net_lwip_unlock();

		delay = ticktime(10);
		if(delay == 0) delay = 1;

		sched_sleep_until(ticks + delay);
	}
}

int net_lwip_init(void) {
	if(net_initialized) return 0;

	mutex_init(&net_lock);

	lwip_init();

	net_initialized = 1;

	return 0;
}

void net_lwip_start(void) {
	if(net_started || !net_initialized) return;

	if(thread_init(&net_thread, net_stack, sizeof(net_stack), net_thread_entry, NULL) != 0) return;

	sched_add(&net_thread);

	net_started = 1;
}
