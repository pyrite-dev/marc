#include <unistd.h>

#include <sys/types.h>

pid_t getpgrp(void) {
	return getpgid(0);
}
