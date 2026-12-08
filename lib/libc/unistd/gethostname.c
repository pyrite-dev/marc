#include <unistd.h>
#include <errno.h>
#include <string.h>

#include <sys/utsname.h>

int gethostname(char* name, size_t len) {
	struct utsname uts;
	size_t	       namelen;

	if(name == NULL || len == 0) {
		errno = EINVAL;
		return -1;
	}

	if(uname(&uts) < 0) return -1;

	namelen = strlen(uts.nodename);

	if(namelen + 1 > len) {
		memcpy(name, uts.nodename, len - 1);
		name[len - 1] = '\0';

		errno = ENAMETOOLONG;
		return -1;
	}

	strcpy(name, uts.nodename);

	return 0;
}
