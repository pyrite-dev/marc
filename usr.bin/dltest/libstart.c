#include <stdio.h>

int start_val = 1;

__attribute__((constructor)) static void libstart_ctor(void) {
	printf("libstart: ctor\n");
}

__attribute__((destructor)) static void libstart_dtor(void) {
	printf("libstart: dtor\n");
}
