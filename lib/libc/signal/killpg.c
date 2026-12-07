#include <signal.h>

#include <sys/types.h>

int killpg(pid_t pgrp, int sig) {
	return kill(-pgrp, sig);
}
