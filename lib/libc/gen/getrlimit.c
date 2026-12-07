#include <sys/resource.h>

#include <errno.h>

/* TODO: actual syscall... */

int getrlimit(int resource, struct rlimit* rlp) {
	if(resource < 0 || resource >= RLIM_NLIMITS) {
		errno = EINVAL;
		return -1;
	}

	rlp->rlim_cur = RLIM_INFINITY;
	rlp->rlim_max = RLIM_INFINITY;

	return 0;
}

int setrlimit(int resource, const struct rlimit* rlp) {
	if(resource < 0 || resource >= RLIM_NLIMITS) {
		errno = EINVAL;
		return -1;
	}

	return 0;
}
