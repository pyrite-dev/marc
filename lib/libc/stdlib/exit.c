#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>

void exit(int status) {
	fflush(NULL);

	_exit(status);

	while(1);
}
