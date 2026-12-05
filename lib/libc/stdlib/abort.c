#include <stdlib.h>
#include <stdio.h>
#include <signal.h>
#include <unistd.h>

void abort(void) {
	fflush(NULL);
	kill(getpid(), SIGABRT);
	_exit(134);

	while(1);
}
