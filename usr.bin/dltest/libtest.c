#include <stdio.h>

extern int dep_func(void);

int test_val = 42;

__attribute__((constructor)) static void libtest_ctor(void) {
	printf("libtest: ctor\n");
}

__attribute__((destructor)) static void libtest_dtor(void) {
	printf("libtest: dtor\n");
}

int test_func(int x) {
	printf("libtest: test_val=%d\n", test_val);
	return x + test_val + dep_func();
}
