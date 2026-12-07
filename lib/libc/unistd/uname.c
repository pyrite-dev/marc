#include <sys/utsname.h>
#include <sys/syscall.h>

#include <errno.h>

int uname(struct utsname* buf) {
	int r = _syscall(SYS_uname, (reg_t)buf, 0, 0, 0, 0);

	if(r < 0) {
		errno = -r;
		return -1;
	}

	return r;
}
