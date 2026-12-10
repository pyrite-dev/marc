#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

#define ATEXIT_MAX 32

static void (*atexit_funcs[ATEXIT_MAX])(void);
static int atexit_count;
static int exiting;

int atexit(void (*fn)(void)) {
	if(fn == NULL || atexit_count >= ATEXIT_MAX) return -1;

	atexit_funcs[atexit_count++] = fn;

	return 0;
}

void exit(int status) {
	if(!exiting) {
		exiting = 1;

		while(atexit_count > 0) {
			void (*fn)(void) = atexit_funcs[--atexit_count];

			if(fn != NULL) fn();
		}
	}

	fflush(NULL);

	_exit(status);

	while(1);
}
