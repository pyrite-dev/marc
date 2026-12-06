#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

void assert_body(const char* msg) {
	fprintf(stderr, "%s", msg);
	abort();
}
