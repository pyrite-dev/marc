/* TODO: proper impl */
int __libc_atomic_xchg(volatile int* ptr, int value) {
	int old = *ptr;
	*ptr	= value;
	return old;
}

int __libc_atomic_cas(volatile int* ptr, int oldv, int value) {
	if(*ptr != oldv) return 0;
	*ptr = value;
	return 1;
}

int __libc_atomic_add(volatile int* ptr, int value) {
	int old = *ptr;
	*ptr	= old + value;
	return old;
}

int __libc_atomic_load(volatile int* ptr) {
	return *ptr;
}

void __libc_atomic_store(volatile int* ptr, int value) {
	*ptr = value;
}
