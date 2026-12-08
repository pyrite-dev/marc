#include <unistd.h>
#include <pwd.h>
#include <errno.h>
#include <string.h>

#include <sys/syscall.h>

int getlogin_r(char* buf, size_t size) {
	struct passwd* pw;
	int	       r;

	r = _syscall(SYS_getlogin, (reg_t)buf, (reg_t)size, 0, 0, 0);
	if(r == 0 && buf[0] != '\0') return 0;
	if(r < 0 && -r == ERANGE) return ERANGE;

	pw = getpwuid(getuid());
	if(pw == NULL || pw->pw_name == NULL) return ENOENT;

	if(strlen(pw->pw_name) + 1 > size) return ERANGE;

	strcpy(buf, pw->pw_name);

	return 0;
}

char* getlogin(void) {
	static char buf[64];
	int	    error;

	error = getlogin_r(buf, sizeof(buf));
	if(error != 0) {
		errno = error;
		return NULL;
	}

	return buf;
}
