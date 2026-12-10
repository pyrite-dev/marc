#include <stdio.h>

int dep_val = 0;

__attribute__((constructor)) static void libdep_ctor(void) {
	printf("libdep: ctor\n");
}

__attribute__((destructor)) static void libdep_dtor(void) {
	printf("libdep: dtor\n");
}

int dep_func(void) {
	return dep_val;
}
