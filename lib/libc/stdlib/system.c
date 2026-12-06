#include <stdlib.h>
#include <unistd.h>

#include <sys/types.h>
#include <sys/wait.h>

int system(const char* command) {
	pid_t pid;
	int   status;

	if(command == NULL) {
		return access("/bin/sh", F_OK) == 0 ? 1 : 0;
	}

	if((pid = fork()) == 0) {
		execl("/bin/sh", "sh", "-c", command, (char*)NULL);

		_exit(-1);
	} else {
		return -1;
	}

	waitpid(pid, &status, 0);

	return status;
}
