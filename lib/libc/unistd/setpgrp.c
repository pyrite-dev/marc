#include <unistd.h>

int setpgrp(pid_t pid, pid_t pgid) {
	return setpgid(pid, pgid);
}
