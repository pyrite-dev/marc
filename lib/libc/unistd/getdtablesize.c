#include <unistd.h>

#include <sys/param.h>
#include <sys/resource.h>
#include <sys/file.h>

int getdtablesize(void) {
	struct rlimit rl;

	if(getrlimit(RLIMIT_NOFILE, &rl) == 0) {
		if(rl.rlim_cur == RLIM_INFINITY || rl.rlim_cur > NFILE) return NFILE;

		return (int)rl.rlim_cur;
	}

	return NFILE;
}
