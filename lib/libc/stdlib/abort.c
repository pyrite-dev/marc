#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

/* TODO: fire SIGABRT */
void abort(void) {
	fflush(NULL);
	_exit(134);

	while(1)
		;
}
