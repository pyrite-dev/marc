#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>

int main(int argc, char** argv){
	time_t startup;

        if (getuid() != 0) {
                fprintf(stderr, "init: %s\n", strerror(EPERM));
                exit(1);
        }

        if (getpid() != 1) {
                fprintf(stderr, "init: already running\n");
                exit(1);
        }

	time(&startup);

	printf("%s", ctime(&startup));
}
