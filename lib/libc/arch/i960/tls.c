#include <stddef.h>
#include <sys/syscall.h>

void* __pthread_get_tp(void) {
	return (void*)_syscall(SYS_get_thread_area, 0, 0, 0, 0, 0);
}

void* __tls_get_addr(void* info) {
	unsigned int*  ti = info;
	unsigned char* tp = __pthread_get_tp();

	return tp - ti[0] + ti[1];
}

void* ___tls_get_addr(void* info) {
	return __tls_get_addr(info);
}
