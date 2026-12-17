#include <stddef.h>

unsigned int __pthread_get_tp(void) {
	return 0;
}

void* __tls_get_addr(void* info) {
	(void)info;
	return NULL;
}

void* ___tls_get_addr(void* info) {
	return __tls_get_addr(info);
}
